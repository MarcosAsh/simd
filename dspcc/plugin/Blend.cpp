#include "Folds.h"

#include "llvm/Analysis/VectorUtils.h"
#include "llvm/IR/IntrinsicsAArch64.h"
#include "llvm/IR/IntrinsicsX86.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PatternMatch.h"

using namespace llvm;
using namespace llvm::PatternMatch;

static Value *createByteAverage(IRBuilder<> &Builder, Value *A, Value *C,
                                bool Round) {
  Type *Wide = A->getType()->getExtendedType();
  Value *Sum = Builder.CreateAdd(Builder.CreateZExt(A, Wide),
                                 Builder.CreateZExt(C, Wide));
  if (Round)
    Sum = Builder.CreateAdd(Sum, ConstantInt::get(Wide, 1));
  return Builder.CreateTrunc(Builder.CreateLShr(Sum, 1), A->getType());
}

bool dspcc::foldFilter3(Instruction &I) {
  if (!I.getType()->isIntOrIntVectorTy(8))
    return false;

  Value *Left, *Center, *Right, *Sum;
  if (!match(&I, m_Trunc(m_LShr(m_Value(Sum), m_SpecificInt(2)))) ||
      Sum->getType()->getScalarSizeInBits() < 10)
    return false;
  auto Biased = m_c_Add(m_ZExt(m_Value(Left)), m_SpecificInt(2));
  auto Doubled = m_Shl(m_ZExt(m_Value(Center)), m_One());
  if (!match(Sum, m_c_Add(m_c_Add(Biased, Doubled), m_ZExt(m_Value(Right)))) ||
      Left->getType() != I.getType() || Center->getType() != I.getType() ||
      Right->getType() != I.getType())
    return false;

  IRBuilder<> Builder(&I);
  bool UseRoundedAverage = I.getModule()->getTargetTriple().isX86();
  // For bytes, floor_avg(a, b) = ~ceil_avg(~a, ~b).
  if (UseRoundedAverage) {
    Left = Builder.CreateNot(Left);
    Right = Builder.CreateNot(Right);
  }
  Value *Outer = createByteAverage(Builder, Left, Right, UseRoundedAverage);
  if (UseRoundedAverage)
    Outer = Builder.CreateNot(Outer);
  I.replaceAllUsesWith(createByteAverage(Builder, Outer, Center, true));
  return true;
}

bool dspcc::foldAvg4(Instruction &I) {
  if (!I.getType()->isIntOrIntVectorTy(8) ||
      !I.getModule()->getTargetTriple().isX86())
    return false;

  Value *A, *B, *C, *D, *Sum;
  if (!match(&I, m_Trunc(m_LShr(m_Value(Sum), m_SpecificInt(2)))) ||
      Sum->getType()->getScalarSizeInBits() < 10)
    return false;
  auto AB = m_c_Add(m_c_Add(m_ZExt(m_Value(A)), m_SpecificInt(2)),
                    m_ZExt(m_Value(B)));
  if (!match(Sum,
             m_c_Add(m_c_Add(AB, m_ZExt(m_Value(C))), m_ZExt(m_Value(D)))) ||
      A->getType() != I.getType() || B->getType() != I.getType() ||
      C->getType() != I.getType() || D->getType() != I.getType())
    return false;

  IRBuilder<> Builder(&I);
  A = Builder.CreateFreeze(A);
  B = Builder.CreateFreeze(B);
  C = Builder.CreateFreeze(C);
  D = Builder.CreateFreeze(D);
  Value *X = createByteAverage(Builder, A, B, true);
  Value *Y = createByteAverage(Builder, C, D, true);
  Value *OddPair =
      Builder.CreateOr(Builder.CreateXor(A, B), Builder.CreateXor(C, D));
  // The last average rounds one too high if a pair rounded up and X + Y is odd.
  Value *Carry = Builder.CreateAnd(
      Builder.CreateAnd(OddPair, Builder.CreateXor(X, Y)),
      ConstantInt::get(I.getType(), 1));
  I.replaceAllUsesWith(
      Builder.CreateSub(createByteAverage(Builder, X, Y, true), Carry));
  return true;
}

static bool matchBlendProducts(Value *Plain, Value *Complemented,
                               bool Weight256, Value *&A, Value *&B,
                               Value *&Alpha) {
  Value *Weight;
  auto Pixel = m_ZExt(m_Value(B));
  auto W = m_Value(Weight);
  bool Found =
      Weight256
          ? match(Complemented, m_c_Mul(Pixel, m_Sub(m_SpecificInt(256), W)))
          : match(Complemented, m_c_Mul(Pixel, m_c_Xor(W, m_SpecificInt(255))));
  return Found && match(Weight, m_ZExt(m_Value(Alpha))) &&
         match(Plain, m_c_Mul(m_Specific(Weight), m_ZExt(m_Value(A)))) &&
         A->getType()->isIntegerTy(8) && B->getType()->isIntegerTy(8) &&
         Alpha->getType()->isIntegerTy(8);
}

static Value *roundedBlend255(IRBuilder<> &Builder, Value *Total, bool X86) {
  // For sums up to 255 * 255, (x + 128) * 257 >> 16 is rounded x / 255.
  if (!X86)
    Total = Builder.CreateFreeze(Total);
  Value *Biased = Builder.CreateNUWAdd(Total, Builder.getInt16(128));
  if (X86) {
    Value *Wide = Builder.CreateZExt(Biased, Builder.getInt32Ty());
    return Builder.CreateLShr(Builder.CreateNUWMul(Wide, Builder.getInt32(257)),
                              16);
  }
  return Builder.CreateLShr(
      Builder.CreateNUWAdd(Biased, Builder.CreateLShr(Biased, 8)), 8);
}

bool dspcc::foldAlphaBlend(Instruction &I) {
  if (!I.getType()->isIntegerTy(8))
    return false;

  Value *Sum;
  bool Exact = match(&I, m_Trunc(m_UDiv(m_Value(Sum), m_SpecificInt(255))));
  if (!Exact && !match(&I, m_Trunc(m_LShr(m_Value(Sum), m_SpecificInt(8)))))
    return false;
  if (!Sum->getType()->isIntegerTy(32))
    return false;

  Value *P, *Q;
  const APInt *Bias;
  if (!match(Sum, m_c_Add(m_c_Add(m_Value(P), m_APInt(Bias)), m_Value(Q))) &&
      !match(Sum, m_c_Add(m_Add(m_Value(P), m_Value(Q)), m_APInt(Bias))))
    return false;
  bool Weight256 = !Exact && *Bias == 128;
  if (!Weight256 && *Bias != 127)
    return false;

  Value *A, *B, *Alpha;
  if (!matchBlendProducts(P, Q, Weight256, A, B, Alpha) &&
      !matchBlendProducts(Q, P, Weight256, A, B, Alpha))
    return false;

  IRBuilder<> Builder(&I);
  Type *Word = Builder.getInt16Ty();
  Value *Result;
  if (Weight256) {
    B = Builder.CreateFreeze(B);
    Value *Delta = Builder.CreateSub(Builder.CreateZExt(A, Word),
                                     Builder.CreateZExt(B, Word));
    Value *Product = Builder.CreateMul(Delta, Builder.CreateZExt(Alpha, Word));
    Value *High = Builder.CreateLShr(
        Builder.CreateAdd(Product, Builder.getInt16(128)), 8);
    Result = Builder.CreateAdd(B, Builder.CreateTrunc(High, I.getType()));
  } else {
    Alpha = Builder.CreateFreeze(Alpha);
    Value *Left = Builder.CreateMul(Builder.CreateZExt(A, Word),
                                    Builder.CreateZExt(Alpha, Word));
    Value *Right =
        Builder.CreateMul(Builder.CreateZExt(B, Word),
                          Builder.CreateZExt(Builder.CreateNot(Alpha), Word));
    Value *Total = Builder.CreateNUWAdd(Left, Right);
    if (Exact)
      Result = roundedBlend255(Builder, Total,
                               I.getModule()->getTargetTriple().isX86());
    else
      Result = Builder.CreateLShr(
          Builder.CreateNUWAdd(Total, Builder.getInt16(127)), 8);
    Result = Builder.CreateTrunc(Result, I.getType(), "", /*IsNUW=*/true);
  }
  I.replaceAllUsesWith(Result);
  return true;
}

static bool foldNeonBlend(Instruction &I, unsigned Lanes) {
  if (Lanes != 4 && Lanes != 8 && Lanes != 16)
    return false;

  Value *Biased = nullptr, *Total;
  auto High = m_OneUse(m_LShr(m_Deferred(Biased), m_SpecificInt(8)));
  auto Sum = m_OneUse(m_c_Add(m_Value(Biased), High));
  if (!match(&I, m_Trunc(m_OneUse(m_LShr(Sum, m_SpecificInt(8))))) ||
      !Biased->getType()->getScalarType()->isIntegerTy(16) ||
      !match(Biased, m_NUWAdd(m_Value(Total), m_SpecificInt(128))))
    return false;

  IRBuilder<> Builder(&I);
  Total = dspcc::freezeForReuse(Builder, Total);
  Type *Bytes = FixedVectorType::get(Builder.getInt8Ty(), 8);
  auto Narrow = [&](unsigned Start) {
    Value *Part = dspcc::extractWordGroup(Builder, Total, Start, 8);
    Value *Shift = ConstantInt::get(Part->getType(), -8);
    Value *High = Builder.CreateBinaryIntrinsic(Intrinsic::aarch64_neon_urshl,
                                                Part, Shift);
    return Builder.CreateIntrinsic(Bytes, Intrinsic::aarch64_neon_raddhn,
                                   {Part, High});
  };
  Value *Result = Narrow(0);
  if (Lanes == 16)
    Result = concatenateVectors(Builder, {Result, Narrow(8)});
  else if (Lanes == 4)
    Result = dspcc::extractLowBytes(Builder, Result);
  I.replaceAllUsesWith(Result);
  return true;
}

static bool foldAVX2Blend(Instruction &I) {
  auto *Trunc = dyn_cast<TruncInst>(&I);
  if (!Trunc || !Trunc->hasNoUnsignedWrap() ||
      !Trunc->getSrcTy()->getScalarType()->isIntegerTy(32))
    return false;

  Value *A, *B, *C, *D;
  auto Product = [](Value *&X, Value *&Y) {
    return m_OneUse(m_Mul(m_ZExt(m_Value(X)), m_ZExt(m_Value(Y))));
  };
  auto Total = m_OneUse(m_Add(Product(A, B), Product(C, D)));
  auto Biased = m_OneUse(m_Add(Total, m_SpecificInt(128)));
  Value *Words;
  auto Scaled = m_OneUse(m_Mul(m_ZExt(m_Value(Words)), m_SpecificInt(257)));
  if (!match(Trunc, m_Trunc(m_OneUse(m_LShr(Scaled, m_SpecificInt(16))))) ||
      !Words->getType()->getScalarType()->isIntegerTy(16) ||
      !match(Words, Biased) || A->getType() != I.getType() ||
      B->getType() != I.getType() || C->getType() != I.getType() ||
      D->getType() != I.getType())
    return false;

  IRBuilder<> Builder(&I);
  Type *WordTy = FixedVectorType::get(Builder.getInt16Ty(), 16);
  A = dspcc::freezeForReuse(Builder, A);
  B = dspcc::freezeForReuse(Builder, B);
  C = dspcc::freezeForReuse(Builder, C);
  D = dspcc::freezeForReuse(Builder, D);
  auto Half = [&](int Start) {
    SmallVector<int, 32> Mask;
    for (int Lane : {0, 16})
      for (int Byte = 0; Byte != 8; ++Byte)
        Mask.append({Lane + Start + Byte, 32});
    auto Unpack = [&](Value *V) {
      Value *Bytes = Builder.CreateShuffleVector(
          V, Constant::getNullValue(I.getType()), Mask);
      return Builder.CreateBitCast(Bytes, WordTy);
    };
    Value *Left = Builder.CreateMul(Unpack(A), Unpack(B));
    Value *Right = Builder.CreateMul(Unpack(C), Unpack(D));
    Value *Sum = Builder.CreateAdd(Left, Right);
    Value *Biased = Builder.CreateAdd(Sum, ConstantInt::get(WordTy, 128));
    return Builder.CreateIntrinsic(Intrinsic::x86_avx2_pmulhu_w,
                                   {Biased, ConstantInt::get(WordTy, 257)});
  };
  Value *Low = Half(0);
  Value *High = Half(8);
  I.replaceAllUsesWith(
      Builder.CreateIntrinsic(Intrinsic::x86_avx2_packuswb, {Low, High}));
  return true;
}

bool dspcc::foldRoundedBlend(Instruction &I, const TargetFeatures &Features) {
  auto *Ty = dyn_cast<FixedVectorType>(I.getType());
  if (!Ty || !Ty->getElementType()->isIntegerTy(8))
    return false;
  if (Features.Neon)
    return foldNeonBlend(I, Ty->getNumElements());
  return Features.AVX2 && Ty->getNumElements() == 32 && foldAVX2Blend(I);
}
