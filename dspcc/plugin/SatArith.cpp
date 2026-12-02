#include "Folds.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/PatternMatch.h"

using namespace llvm;
using namespace llvm::PatternMatch;

bool dspcc::foldSaturatingAdd(Instruction &I) {
  Type *Ty = I.getType();
  if (!Ty->isIntegerTy(8) && !Ty->isIntegerTy(16))
    return false;

  Value *A, *B;
  const APInt *Limit;
  auto Sum = m_OneUse(m_Add(m_ZExt(m_Value(A)), m_ZExt(m_Value(B))));
  if (!match(&I, m_Trunc(m_OneUse(m_c_UMin(Sum, m_APInt(Limit))))))
    return false;
  if (A->getType() != Ty || B->getType() != Ty ||
      !Limit->isMask(Ty->getIntegerBitWidth()))
    return false;

  IRBuilder<> Builder(&I);
  Value *Sat = Builder.CreateBinaryIntrinsic(Intrinsic::uadd_sat, A, B);
  I.replaceAllUsesWith(Sat);
  return true;
}

static bool matchClip(Instruction &I, unsigned Limit, Value *&Wide) {
  auto Nonnegative = m_OneUse(m_c_SMax(m_OneUse(m_Value(Wide)), m_Zero()));
  auto Clamped = m_OneUse(m_c_UMin(Nonnegative, m_SpecificInt(Limit)));
  if (match(&I, m_Trunc(Clamped)))
    return true;

  auto InRange = m_OneUse(m_SpecificICmp(ICmpInst::ICMP_ULT, m_Value(Wide),
                                         m_SpecificInt(Limit + 1)));
  auto NonnegativeSign = m_OneUse(
      m_SpecificICmp(ICmpInst::ICMP_SGT, m_Deferred(Wide), m_AllOnes()));
  auto Mask = m_OneUse(m_SExt(NonnegativeSign));
  auto WideSelect = m_OneUse(m_Select(InRange, m_Deferred(Wide), Mask));
  auto Narrow = m_OneUse(m_Trunc(m_Deferred(Wide)));
  return (match(&I, m_Trunc(WideSelect)) ||
          match(&I, m_Select(InRange, Narrow, Mask))) &&
         Wide->hasNUses(3);
}

static unsigned countPixelSums(Value *Bias, Type *PixelTy) {
  unsigned Count = 0;
  for (User *U : Bias->users()) {
    Value *X;
    if (match(U, m_c_NSWAdd(m_ZExt(m_Value(X)), m_Specific(Bias))) &&
        X->getType() == PixelTy)
      ++Count;
  }
  return Count;
}

static bool foldClippedBias(Instruction &I, Value *Sum, unsigned Limit,
                            const LoopInfo &Loops,
                            const TargetTransformInfo &TTI) {
  Value *Ops[2], *X, *Bias;
  if (!match(Sum, m_NSWAdd(m_Value(Ops[0]), m_Value(Ops[1]))))
    return false;

  Type *Ty = I.getType();
  Loop *L = Loops.getLoopFor(I.getParent());
  // Outside a loop the split only pays if the pixels can share a register.
  unsigned Lanes =
      TTI.getMinVectorRegisterBitWidth() / Ty->getIntegerBitWidth();
  auto Splits = [&](Value *Pixel, Value *B) {
    if (!match(Pixel, m_ZExt(m_Value(X))) || X->getType() != Ty)
      return false;
    if (L)
      return L->isLoopInvariant(B);
    return isa<Constant>(B) || (Lanes && countPixelSums(B, Ty) >= Lanes);
  };
  if (Splits(Ops[0], Ops[1]))
    Bias = Ops[1];
  else if (Splits(Ops[1], Ops[0]))
    Bias = Ops[0];
  else
    return false;

  Instruction *Insert = &I;
  if (L)
    if (BasicBlock *Preheader = L->getLoopPreheader())
      Insert = Preheader->getTerminator();

  IRBuilder<> Builder(Insert);
  Type *WideTy = Bias->getType();
  Value *Low = ConstantInt::getSigned(WideTy, -int64_t(Limit));
  Value *High = ConstantInt::get(WideTy, Limit);
  Bias = Builder.CreateFreeze(Bias);
  Value *Clamped = Builder.CreateBinaryIntrinsic(Intrinsic::smax, Bias, Low);
  Clamped = Builder.CreateBinaryIntrinsic(Intrinsic::smin, Clamped, High);
  Value *Up = Builder.CreateBinaryIntrinsic(Intrinsic::smax, Clamped,
                                            ConstantInt::get(WideTy, 0));
  Value *Down = Builder.CreateSub(Up, Clamped);
  Up = Builder.CreateTrunc(Up, I.getType());
  Down = Builder.CreateTrunc(Down, I.getType());

  Builder.SetInsertPoint(&I);
  Value *Added = Builder.CreateBinaryIntrinsic(Intrinsic::uadd_sat, X, Up);
  Value *Clipped =
      Builder.CreateBinaryIntrinsic(Intrinsic::usub_sat, Added, Down);
  I.replaceAllUsesWith(Clipped);
  return true;
}

bool dspcc::foldSatArith(Instruction &I, const LoopInfo &Loops,
                         const TargetTransformInfo &TTI) {
  Type *Ty = I.getType();
  if (!Ty->isIntegerTy(8) && !Ty->isIntegerTy(16))
    return false;

  unsigned Limit = (1u << Ty->getIntegerBitWidth()) - 1;
  Value *Wide;
  bool FullClip = matchClip(I, Limit, Wide);
  auto Nonnegative = m_OneUse(m_c_SMax(m_OneUse(m_Value(Wide)), m_Zero()));
  if (!FullClip && !match(&I, m_Trunc(Nonnegative)))
    return false;

  Value *A, *B;
  if (!match(Wide, m_Sub(m_ZExt(m_Value(A)), m_ZExt(m_Value(B)))))
    return FullClip && foldClippedBias(I, Wide, Limit, Loops, TTI);
  if (A->getType() != Ty || B->getType() != Ty)
    return false;

  IRBuilder<> Builder(&I);
  Value *Diff = Builder.CreateBinaryIntrinsic(Intrinsic::usub_sat, A, B);
  I.replaceAllUsesWith(Diff);
  return true;
}
