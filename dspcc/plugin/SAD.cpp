#include "Folds.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/Analysis/VectorUtils.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicsAArch64.h"
#include "llvm/IR/IntrinsicsX86.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>

using namespace llvm;
using namespace llvm::PatternMatch;

static bool matchByteDiff(Value *V, Value *&A, Value *&B) {
  auto Sub = m_Sub(m_ZExt(m_Value(A)), m_ZExt(m_Value(B)));
  return match(V, m_ZExtOrSelf(m_Intrinsic<Intrinsic::abs>(Sub))) &&
         A->getType() == B->getType() &&
         A->getType()->getScalarType()->isIntegerTy(8);
}

bool dspcc::foldByteDiff(Instruction &I, const TargetFeatures &Features) {
  Value *Abs, *A, *B;
  if (!match(&I, m_Trunc(m_Value(Abs))) || !matchByteDiff(Abs, A, B) ||
      I.getType() != A->getType() || !Features.Neon)
    return false;
  auto *Ty = dyn_cast<FixedVectorType>(I.getType());
  if (!Ty)
    return false;
  unsigned N = Ty->getNumElements();
  if (N != 4 && N != 8 && N != 16)
    return false;
  IRBuilder<> Builder(&I);
  if (N == 4) {
    auto Mask = createSequentialMask(0, 4, 4);
    A = Builder.CreateShuffleVector(A, Mask);
    B = Builder.CreateShuffleVector(B, Mask);
  }
  Value *Diff =
      Builder.CreateBinaryIntrinsic(Intrinsic::aarch64_neon_uabd, A, B);
  if (N == 4)
    Diff = extractLowBytes(Builder, Diff);
  I.replaceAllUsesWith(Diff);
  return true;
}

namespace {

struct SADPart {
  BinaryOperator *Update;
  PHINode *Phi;
  Value *A;
  Value *B;
};

}

static bool collectParts(Value *Root, BasicBlock *Exit,
                         SmallVectorImpl<SADPart> &Parts) {
  SmallVector<Value *> Pending{Root};
  while (!Pending.empty()) {
    auto *Add = dyn_cast<BinaryOperator>(Pending.pop_back_val());
    if (!Add || Add->getOpcode() != Instruction::Add)
      return false;
    if (Add->getParent() == Exit && Add->hasOneUse()) {
      Pending.push_back(Add->getOperand(0));
      Pending.push_back(Add->getOperand(1));
      continue;
    }
    PHINode *Phi;
    Value *Start, *Step, *A, *B;
    if (!Add->hasNUses(2) || !matchSimpleRecurrence(Add, Phi, Start, Step) ||
        !Phi->hasOneUse() || !match(Start, m_Zero()))
      return false;
    BasicBlock *Body = Add->getParent();
    int Backedge = Phi->getBasicBlockIndex(Body);
    if (Phi->getParent() != Body || Body == Exit || Backedge < 0 ||
        Phi->getIncomingValue(Backedge) != Add ||
        (!Parts.empty() && Parts.front().Phi->getParent() != Body))
      return false;
    if (!matchByteDiff(Step, A, B))
      return false;
    Parts.push_back({Add, Phi, A, B});
  }
  llvm::sort(Parts, [](const SADPart &L, const SADPart &R) {
    return L.Update->comesBefore(R.Update);
  });
  return true;
}

static Value *sadGroup(IRBuilder<> &Builder, ArrayRef<SADPart> Parts, bool Neon,
                       unsigned Width) {
  SmallVector<Value *> Left, Right;
  for (const SADPart &P : Parts) {
    Left.push_back(P.A);
    Right.push_back(P.B);
  }
  Value *A = Left.size() == 1 ? Left[0] : concatenateVectors(Builder, Left);
  Value *B = Right.size() == 1 ? Right[0] : concatenateVectors(Builder, Right);
  if (!Neon)
    return Builder.CreateIntrinsic(Width == 32 ? Intrinsic::x86_avx2_psad_bw
                                               : Intrinsic::x86_sse2_psad_bw,
                                   {A, B});

  return Builder.CreateBinaryIntrinsic(Intrinsic::aarch64_neon_uabd, A, B);
}

static Value *pairwiseAddLong(IRBuilder<> &Builder, Value *V, unsigned Bits) {
  auto *Ty = FixedVectorType::get(Builder.getIntNTy(Bits), 128 / Bits);
  return Builder.CreateIntrinsic(Ty, Intrinsic::aarch64_neon_uaddlp, {V});
}

static Value *accumulateNEON(IRBuilder<> &Builder, Value *Sum,
                             ArrayRef<Value *> &Groups, bool DotProd) {
  Value *Diff = Groups.consume_front();
  unsigned SumBits = Sum->getType()->getScalarSizeInBits();
  if (DotProd && SumBits == 32) {
    auto *Ones = ConstantDataVector::getSplat(16, Builder.getInt8(1));
    return Builder.CreateIntrinsic(Sum->getType(), Intrinsic::aarch64_neon_udot,
                                   {Sum, Diff, Ones});
  }

  Value *Step = pairwiseAddLong(Builder, Diff, 16);
  if (!Groups.empty())
    Step = Builder.CreateAdd(
        Step, pairwiseAddLong(Builder, Groups.consume_front(), 16));
  for (unsigned Bits = 32; Bits <= SumBits; Bits *= 2)
    Step = pairwiseAddLong(Builder, Step, Bits);
  return Builder.CreateAdd(Sum, Step);
}

bool dspcc::foldSAD(Instruction &I, const TargetFeatures &Features) {
  Value *Root;
  if (!match(&I, m_Intrinsic<Intrinsic::vector_reduce_add>(m_Value(Root))) ||
      cast<CallInst>(I).hasOperandBundles() ||
      !wouldInstructionBeTriviallyDead(&I) ||
      (!I.getType()->isIntegerTy(32) && !I.getType()->isIntegerTy(64)))
    return false;
  auto *Ty = dyn_cast<FixedVectorType>(Root->getType());
  SmallVector<SADPart> Parts;
  if (!Ty || !collectParts(Root, I.getParent(), Parts))
    return false;

  unsigned N = Ty->getNumElements();
  unsigned Width = std::min<size_t>(Features.SADWidth, N * Parts.size());
  if ((Width != 16 && Width != 32) || Width % N || Parts.size() % (Width / N))
    return false;
  unsigned PerGroup = Width / N;
  PHINode *First = Parts.front().Phi;
  BasicBlock *Body = First->getParent();
  BasicBlock *Entry =
      First->getIncomingBlock(1 - First->getBasicBlockIndex(Body));
  IRBuilder<> Builder(Body->getTerminator()), ExitBuilder(&I);
  SmallVector<Value *> Groups;
  for (ArrayRef<SADPart> Rest = Parts; !Rest.empty();
       Rest = Rest.drop_front(PerGroup))
    Groups.push_back(
        sadGroup(Builder, Rest.take_front(PerGroup), Features.Neon, Width));

  unsigned SumBits = Features.Neon ? I.getType()->getIntegerBitWidth() : 64;
  auto *SumTy =
      FixedVectorType::get(Builder.getIntNTy(SumBits), Width * 8 / SumBits);
  Value *Total = nullptr;
  ArrayRef<Value *> Rest = Groups;
  while (!Rest.empty()) {
    auto *Sum = PHINode::Create(SumTy, 2, "sad", First->getIterator());
    Sum->addIncoming(Constant::getNullValue(SumTy), Entry);
    Value *Next = Features.Neon
                      ? accumulateNEON(Builder, Sum, Rest, Features.DotProd)
                      : Builder.CreateAdd(Sum, Rest.consume_front());
    Sum->addIncoming(Next, Body);
    Total = Total ? ExitBuilder.CreateAdd(Total, Next) : Next;
  }
  I.replaceAllUsesWith(ExitBuilder.CreateTruncOrBitCast(
      ExitBuilder.CreateAddReduce(Total), I.getType()));
  for (const SADPart &P : Parts)
    P.Phi->setIncomingValueForBlock(Body, PoisonValue::get(Ty));
  return true;
}
