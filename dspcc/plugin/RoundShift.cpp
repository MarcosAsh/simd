#include "Folds.h"
#include "llvm/Analysis/VectorUtils.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicsAArch64.h"
#include "llvm/IR/IntrinsicsX86.h"
#include "llvm/IR/PatternMatch.h"
#include <algorithm>

using namespace llvm;
using namespace llvm::PatternMatch;
using namespace dspcc;

static Value *roundedHighMul(IRBuilder<> &Builder, Value *X, Value *Y,
                             const TargetFeatures &Features) {
  unsigned Lanes = cast<FixedVectorType>(X->getType())->getNumElements();
  unsigned Width;
  Intrinsic::ID ID;
  if (Features.Neon) {
    auto NotIntMin = [](const APInt &C) { return !C.isMinSignedValue(); };
    if (!match(X, m_CheckedInt(NotIntMin)) &&
        !match(Y, m_CheckedInt(NotIntMin)))
      return nullptr;
    Width = std::min(8u, Lanes);
    ID = Intrinsic::aarch64_neon_sqrdmulh;
  } else if (Lanes == 16 && Features.AVX2) {
    Width = 16;
    ID = Intrinsic::x86_avx2_pmul_hr_sw;
  } else if (Features.SSSE3) {
    Width = 8;
    ID = Intrinsic::x86_ssse3_pmul_hr_sw_128;
  } else {
    return nullptr;
  }

  if (Lanes > Width) {
    X = freezeForReuse(Builder, X);
    Y = freezeForReuse(Builder, Y);
  }
  auto Mul = [&](unsigned Start) {
    Value *Left = extractWordGroup(Builder, X, Start, Width);
    Value *Right = extractWordGroup(Builder, Y, Start, Width);
    return Builder.CreateIntrinsic(Left->getType(), ID, {Left, Right});
  };
  Value *Low = Mul(0);
  if (Lanes > Width)
    return concatenateVectors(Builder, {Low, Mul(Width)});
  return extractWordGroup(Builder, Low, 0, Lanes);
}

static Value *roundMul(IRBuilder<> &Builder, Value *Wide,
                       const TargetFeatures &Features) {
  Value *X, *Y;
  auto Product = m_OneUse(m_c_Mul(m_SExt(m_Value(X)), m_Value(Y)));
  auto Biased = m_OneUse(m_c_Add(Product, m_SpecificInt(16384)));
  if (!match(Wide, m_Shr(Biased, m_SpecificInt(15))) ||
      !X->getType()->isIntOrIntVectorTy(16))
    return nullptr;

  auto FitsCoefficient = [](const APInt &C) {
    return C.trunc(31).isSignedIntN(16);
  };
  if (match(Y, m_CheckedInt(FitsCoefficient)))
    Y = Builder.CreateTrunc(Y, X->getType());
  else if (!match(Y, m_SExt(m_Value(Y))) || X->getType() != Y->getType())
    return nullptr;
  return roundedHighMul(Builder, X, Y, Features);
}

static Value *neonRoundNarrow(IRBuilder<> &Builder, Value *X, unsigned Shift,
                              FixedVectorType *Bytes) {
  if (Bytes->getNumElements() == 16)
    X = freezeForReuse(Builder, X);
  auto Narrow = [&](unsigned Start) {
    return Builder.CreateIntrinsic(
        Intrinsic::aarch64_neon_sqrshrun,
        {FixedVectorType::get(Builder.getInt8Ty(), 8)},
        {extractWordGroup(Builder, X, Start, 8), Builder.getInt32(Shift)});
  };
  Value *Low = Narrow(0);
  if (Bytes->getNumElements() == 16)
    return concatenateVectors(Builder, {Low, Narrow(8)});
  if (Bytes->getNumElements() == 8)
    return Low;
  return extractLowBytes(Builder, Low);
}

static Value *roundClip(IRBuilder<> &Builder, Value *Wide,
                        FixedVectorType *Bytes,
                        const TargetFeatures &Features) {
  Value *Rounded, *Limit, *X;
  auto FitsByte =
      m_SpecificICmp(ICmpInst::ICMP_ULT, m_Value(Rounded), m_SpecificInt(256));
  if (!match(Wide, m_Select(FitsByte, m_Deferred(Rounded), m_Value(Limit))))
    return nullptr;

  const APInt *Bias, *Amount;
  auto Biased = m_OneUse(m_c_Add(m_SExt(m_Value(X)), m_APInt(Bias)));
  if (!match(Rounded, m_AShr(Biased, m_APInt(Amount))) ||
      !X->getType()->isIntOrIntVectorTy(16) || Amount->isZero() ||
      Amount->ugt(8))
    return nullptr;
  unsigned Shift = Amount->getZExtValue();
  if (*Bias != (1u << (Shift - 1)))
    return nullptr;
  APInt Threshold = ~Bias->trunc(16);
  if (!match(Limit, m_SExt(m_SpecificICmp(ICmpInst::ICMP_SGT, m_Specific(X),
                                          m_SpecificInt(Threshold)))))
    return nullptr;

  if (Features.Neon)
    return neonRoundNarrow(Builder, X, Shift, Bytes);
  Type *Words = X->getType();
  // Scaling by 2^(15 - Shift) makes pmulhrsw round x / 2^Shift.
  Value *Scaled = roundedHighMul(
      Builder, X, ConstantInt::get(Words, 1u << (15 - Shift)), Features);
  if (!Scaled)
    return nullptr;
  Value *Nonnegative = Builder.CreateBinaryIntrinsic(
      Intrinsic::smax, Scaled, Constant::getNullValue(Words));
  Value *Clipped = Builder.CreateBinaryIntrinsic(Intrinsic::smin, Nonnegative,
                                                 ConstantInt::get(Words, 255));
  return Builder.CreateTrunc(Clipped, Bytes);
}

bool dspcc::foldRoundShift(Instruction &I, const TargetFeatures &Features) {
  auto *Ty = dyn_cast<FixedVectorType>(I.getType());
  if (!Ty || !isa<TruncInst>(I) ||
      !I.getOperand(0)->getType()->isIntOrIntVectorTy(32))
    return false;
  unsigned Lanes = Ty->getNumElements();
  if (Lanes != 4 && Lanes != 8 && Lanes != 16)
    return false;
  IRBuilder<> Builder(&I);
  Value *Rounded = nullptr;
  if (Ty->getElementType()->isIntegerTy(8))
    Rounded = roundClip(Builder, I.getOperand(0), Ty, Features);
  else if (Ty->getElementType()->isIntegerTy(16))
    Rounded = roundMul(Builder, I.getOperand(0), Features);
  if (!Rounded)
    return false;
  I.replaceAllUsesWith(Rounded);
  return true;
}
