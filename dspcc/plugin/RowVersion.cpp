#include "RowVersion.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/BlockFrequencyInfo.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/OptimizationRemarkEmitter.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/Analysis/VectorUtils.h"
#include "llvm/IR/DebugInfo.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Remarks/RemarkStreamer.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Transforms/Utils/Cloning.h"

using namespace llvm;
using namespace llvm::PatternMatch;

namespace {

constexpr char PassName[] = "dsp-version";

struct RowRange {
  Value *Base = nullptr;
  Value *Stride = nullptr;
  Value *Width = nullptr;
  int MinRow = 0, MaxRow = 0;
  int MinCol = 0, MaxCol = 0;
  SmallVector<Value *, 2> Offsets;
};

struct RowPlan {
  Value *Height = nullptr;
  RowRange Dst;
  SmallVector<RowRange, 4> Sources;
  SmallVector<StoreInst *> Stores;
  SmallVector<LoadInst *> Loads;
};

bool definedArg(Value *V) {
  auto *A = dyn_cast<Argument>(V);
  return A && A->hasAttribute(Attribute::NoUndef);
}

bool bufferArg(Value *V) {
  return definedArg(V) && V->getType()->getPointerAddressSpace() == 0;
}

ConstantInt *byteCount(Value *V, unsigned N) {
  return ConstantInt::get(Type::getInt64Ty(V->getContext()), N);
}

Value *tripCount(Loop &L, Loop &Rows, unsigned Minimum) {
  PHINode *IV = L.getCanonicalInductionVariable();
  BasicBlock *Latch = L.getLoopLatch();
  if (!IV || !Latch || L.getExitingBlock() != Latch)
    return nullptr;
  auto *Br = dyn_cast<BranchInst>(Latch->getTerminator());
  Value *Count;
  CmpPredicate Pred;
  if (!Br || !Br->isConditional() || Br->getSuccessor(1) != L.getHeader() ||
      !match(Br->getCondition(),
             m_ICmp(Pred, m_Specific(IV->getIncomingValueForBlock(Latch)),
                    m_Value(Count))) ||
      Pred != ICmpInst::ICMP_EQ || !Rows.isLoopInvariant(Count) ||
      Count->getType()->getIntegerBitWidth() > 64)
    return nullptr;
  if (auto *C = dyn_cast<ConstantInt>(Count))
    return C->getValue().uge(Minimum) ? C : nullptr;
  Value *Input = Count;
  if (auto *Ext = dyn_cast<ZExtInst>(Count))
    Input = Ext->getOperand(0);
  return definedArg(Input) ? Count : nullptr;
}

GetElementPtrInst *byteGEP(Value *V) {
  auto *G = dyn_cast<GetElementPtrInst>(V);
  if (!G || !G->getSourceElementType()->isIntegerTy(8) ||
      G->getNumIndices() != 1 || !G->getOperand(1)->getType()->isIntegerTy(64))
    return nullptr;
  return G;
}

Value *lookupBytes(LoadInst &Load, RowRange &R) {
  auto *Addr = dyn_cast<GetElementPtrInst>(Load.getPointerOperand());
  if (!Addr || !Load.getType()->isIntegerTy(16) || Addr->getNumIndices() != 1 ||
      Addr->getSourceElementType() != Load.getType() ||
      !bufferArg(Addr->getPointerOperand()))
    return nullptr;
  auto *Ext = dyn_cast<ZExtInst>(Addr->getOperand(1));
  if (!Ext || !Ext->getType()->isIntegerTy(64))
    return nullptr;
  auto *Index = dyn_cast<LoadInst>(Ext->getOperand(0));
  if (!Index || !Index->isSimple() || !Index->getType()->isIntegerTy(8))
    return nullptr;
  auto *Map = dyn_cast<GetElementPtrInst>(Index->getPointerOperand());
  if (!Map || !Map->isInBounds() || Map->getNumIndices() != 2 ||
      !match(Map->getOperand(1), m_Zero()))
    return nullptr;
  auto *G = dyn_cast<GlobalVariable>(Map->getPointerOperand());
  if (!G || !G->isConstant() || !G->hasDefinitiveInitializer() ||
      Map->getSourceElementType() != G->getValueType())
    return nullptr;
  auto *Bytes = dyn_cast<ConstantDataArray>(G->getInitializer());
  if (!Bytes || !Bytes->getElementType()->isIntegerTy(8) ||
      Bytes->getNumElements() > 16)
    return nullptr;
  unsigned Max = 0;
  for (unsigned I = 0; I != Bytes->getNumElements(); ++I)
    Max = std::max(Max, unsigned(Bytes->getElementAsInteger(I)));
  R.Base = Addr->getPointerOperand();
  return byteCount(&Load, 2 * (Max + 1));
}

bool tapOffset(Value *Index, Value *Stride, int &Row, int &Column) {
  ConstantInt *K;
  if (match(Index, m_ConstantInt(K)) && K->getValue().isSignedIntN(8)) {
    Column += K->getSExtValue();
    return true;
  }
  if (Index == Stride) {
    ++Row;
    return true;
  }
  if (!Stride)
    return false;
  if (match(Index, m_Mul(m_Specific(Stride), m_ConstantInt(K))) &&
      K->getValue().isSignedIntN(4)) {
    Row += K->getSExtValue();
    return true;
  }
  if (match(Index, m_Shl(m_Specific(Stride), m_ConstantInt(K))) &&
      K->getValue().ult(4)) {
    Row += 1 << K->getZExtValue();
    return true;
  }
  Value *Tap;
  if (match(Index, m_Sub(m_ConstantInt(K), m_Value(Tap))) &&
      K->getValue().isSignedIntN(8) && !isa<ConstantInt>(Tap)) {
    if (Tap == Stride) {
      --Row;
    } else if (match(Tap, m_Shl(m_Specific(Stride), m_One()))) {
      Row -= 2;
    } else {
      return false;
    }
    Column += K->getSExtValue();
    return true;
  }
  return false;
}

bool pixelRange(Value *Ptr, Loop &Rows, Loop *Pixels, const RowPlan &P,
                RowRange &R, int &Row, int &Column) {
  SmallVector<GetElementPtrInst *, 4> Address;
  while (auto *G = byteGEP(Ptr)) {
    if (Address.size() == 4)
      return false;
    Address.push_back(G);
    Ptr = G->getPointerOperand();
  }
  if (auto *Phi = dyn_cast<PHINode>(Ptr)) {
    if (Phi->getParent() != Rows.getHeader())
      return false;
    Value *Next = Phi->getIncomingValueForBlock(Rows.getLoopLatch());
    auto *Step = byteGEP(Next);
    if (!Step || Step->getPointerOperand() != Phi)
      return false;
    R.Stride = Step->getOperand(1);
    if (auto *C = dyn_cast<ConstantInt>(R.Stride)) {
      if (C->isNegative())
        return false;
    } else if (!definedArg(R.Stride)) {
      return false;
    }
    Ptr = Phi->getIncomingValueForBlock(Rows.getLoopPreheader());
  }
  if (!bufferArg(Ptr))
    return false;
  R.Base = Ptr;
  R.Width = byteCount(Ptr, 1);
  if (Pixels) {
    if (Address.empty() || Address.front()->getOperand(1) !=
                               Pixels->getCanonicalInductionVariable())
      return false;
    Address.erase(Address.begin());
    R.Width = P.Dst.Width;
  }
  for (GetElementPtrInst *G : reverse(Address)) {
    Value *Index = G->getOperand(1);
    if (tapOffset(Index, R.Stride, Row, Column))
      continue;
    if (Pixels && Rows.contains(G) && Rows.isLoopInvariant(Index) &&
        !isa<UndefValue>(Index)) {
      R.Offsets.push_back(Index);
      continue;
    }
    ConstantInt *Last;
    auto *Height = dyn_cast<ConstantInt>(P.Height);
    if (Address.size() == 1 && !R.Stride && Height &&
        match(Index, m_Sub(m_ConstantInt(Last),
                           m_Specific(Rows.getCanonicalInductionVariable()))) &&
        Height->getValue() - 1 == Last->getValue()) {
      R.Stride = byteCount(Ptr, 1);
      continue;
    }
    return false;
  }
  return true;
}

void mergeSource(RowPlan &P, RowRange &R, int Row, int Column) {
  auto It = llvm::find_if(P.Sources, [&](const RowRange &S) {
    return S.Base == R.Base && S.Stride == R.Stride && S.Width == R.Width &&
           S.Offsets == R.Offsets;
  });
  if (It == P.Sources.end()) {
    P.Sources.push_back(R);
    It = P.Sources.end() - 1;
  }
  It->MinRow = std::min(It->MinRow, Row);
  It->MaxRow = std::max(It->MaxRow, Row);
  It->MinCol = std::min(It->MinCol, Column);
  It->MaxCol = std::max(It->MaxCol, Column);
}

const char *planRows(Loop &Rows, RowPlan &P, FunctionAnalysisManager &AM) {
  P.Height = tripCount(Rows, Rows, 4);
  if (!P.Height)
    return "unsupported row trip count";
  Loop *Pixels = nullptr;
  if (Rows.getNumBlocks() != 1) {
    if (Rows.getNumBlocks() != 3 || Rows.getSubLoops().size() != 1)
      return "unsupported row loop shape";
    Pixels = Rows.getSubLoops().front();
    if (Pixels->getNumBlocks() != 1 ||
        Rows.getHeader()->getSingleSuccessor() != Pixels->getHeader() ||
        Pixels->getExitBlock() != Rows.getLoopLatch())
      return "unsupported pixel loop shape";
    P.Dst.Width = tripCount(*Pixels, Rows, 8);
    if (!P.Dst.Width)
      return "unsupported pixel trip count";
  }

  bool HasLookup = false;
  unsigned PixelReads = 0;
  uint64_t Columns = 0;
  BasicBlock *Body = Pixels ? Pixels->getHeader() : Rows.getHeader();
  for (BasicBlock *BB : Rows.blocks()) {
    for (Instruction &I : *BB) {
      if (I.getMetadata(LLVMContext::MD_alias_scope) ||
          I.getMetadata(LLVMContext::MD_noalias))
        return "loop already has alias scopes";
      if (auto *C = dyn_cast<CallBase>(&I)) {
        if (!isTriviallyVectorizable(C->getIntrinsicID()) ||
            C->mayHaveSideEffects() || C->isConvergent() ||
            C->cannotDuplicate() || C->hasOperandBundles())
          return "unsupported call";
      }
      if (!I.mayReadOrWriteMemory())
        continue;
      auto *Load = dyn_cast<LoadInst>(&I);
      auto *Store = dyn_cast<StoreInst>(&I);
      if (BB != Body || !(Load ? Load->isSimple() : Store && Store->isSimple()))
        return "unsupported memory access";
      Value *Ptr =
          Load ? Load->getPointerOperand() : Store->getPointerOperand();
      RowRange R;
      int Row = 0, Column = 0;
      if (Load) {
        P.Loads.push_back(Load);
        auto *G = dyn_cast<GlobalVariable>(Ptr->stripInBoundsOffsets());
        if (G && G->isConstant())
          continue;
        if (Pixels && (R.Width = lookupBytes(*Load, R))) {
          HasLookup = true;
        } else {
          if (!Load->getType()->isIntegerTy(8) ||
              !pixelRange(Ptr, Rows, Pixels, P, R, Row, Column))
            return "unsupported source access";
          ++PixelReads;
        }
        mergeSource(P, R, Row, Column);
      } else {
        if (!Store->getValueOperand()->getType()->isIntegerTy(8) ||
            !pixelRange(Ptr, Rows, Pixels, P, R, Row, Column) || !R.Stride ||
            !R.Offsets.empty() || Row || Column < 0 || Column >= 64 ||
            (Columns & (uint64_t(1) << Column)) || (Pixels && Column != 0))
          return "unsupported destination access";
        if (!P.Stores.empty() &&
            (R.Base != P.Dst.Base || R.Stride != P.Dst.Stride))
          return "stores have different bases or strides";
        P.Dst = R;
        P.Stores.push_back(Store);
        Columns |= uint64_t(1) << Column;
      }
    }
  }
  if (Pixels) {
    if (!HasLookup || !PixelReads || P.Stores.empty())
      return "pixel loop lacks a lookup, pixel read or store";
  } else {
    if (P.Stores.size() < 8 || PixelReads < 2 || !isMask_64(Columns))
      return "unrolled row needs eight contiguous stores and two pixel reads";
    P.Dst.Width = byteCount(P.Dst.Base, P.Stores.size());
  }

  auto *Dst = cast<Argument>(P.Dst.Base);
  if (Dst->hasNoAliasAttr())
    return "destination is already noalias";
  if (P.Sources.size() > 4)
    return "more than four source ranges";
  if (llvm::any_of(P.Sources, [&](const RowRange &R) { return R.Base == Dst; }))
    return "source and destination have the same base";
  if (llvm::all_of(P.Sources, [](const RowRange &R) {
        return cast<Argument>(R.Base)->hasNoAliasAttr();
      }))
    return "all sources are already noalias";
  if (!Rows.isSafeToClone())
    return "loop cannot be cloned safely";
  Function &F = *Dst->getParent();
  if (!Rows.isLCSSAForm(AM.getResult<DominatorTreeAnalysis>(F), false))
    return "loop is not in LCSSA form";
  auto &BFI = AM.getResult<BlockFrequencyAnalysis>(F);
  if (BFI.getBlockFreq(Rows.getLoopPreheader()).getFrequency() <
      BFI.getEntryFreq().getFrequency() / 64)
    return "loop preheader is cold";
  return nullptr;
}

ore::NV pointerArg(StringRef Key, Value *Base) {
  auto *A = dyn_cast<Argument>(getUnderlyingObject(Base));
  if (!A)
    return ore::NV(Key, Base);
  StringRef Name = A->getName();
  if (Name.empty()) {
    for (DbgVariableRecord *D : findDVRValues(A)) {
      DILocalVariable *V = D->getVariable();
      if (V->getArg() == A->getArgNo() + 1 &&
          V->getScope()->getSubprogram() == A->getParent()->getSubprogram() &&
          !D->getDebugLoc()->getInlinedAt() &&
          !D->getExpression()->getNumElements()) {
        Name = V->getName();
        break;
      }
    }
  }
  std::string Index = ("arg " + Twine(A->getArgNo())).str();
  return ore::NV(Key, Name.empty() ? Index : (Name + " (" + Index + ")").str());
}

OptimizationRemark versionedRemark(Loop &L, const RowPlan &P) {
  OptimizationRemark R(PassName, "Versioned", L.getStartLoc(), L.getHeader());
  R << "versioned row loop in "
    << ore::NV("Function", L.getHeader()->getParent()->getName())
    << ": checked " << pointerArg("Destination", P.Dst.Base);
  SmallPtrSet<Value *, 4> Seen;
  for (const RowRange &S : P.Sources)
    if (Seen.insert(S.Base).second)
      R << (Seen.size() == 1 ? " against " : ", ")
        << pointerArg("Source", S.Base);
  return R;
}

struct ByteRange {
  Value *Begin;
  Value *End;
};

class RowGuard {
  IRBuilder<> &B;
  ValueToValueMapTy &Map;
  Value *LastRow;
  Value *Safe;

  Value *checked(Intrinsic::ID Op, Value *A, Value *C) {
    Value *Pair = B.CreateBinaryIntrinsic(Op, A, C);
    require(B.CreateNot(B.CreateExtractValue(Pair, 1)));
    return B.CreateExtractValue(Pair, 0);
  }

  void require(Value *Condition) { Safe = B.CreateAnd(Safe, Condition); }

  Value *index(Value *V) {
    if (!isGuaranteedNotToBeUndefOrPoison(V)) {
      Value *Frozen = Map.lookup(V);
      if (!Frozen)
        Map[V] = Frozen = B.CreateFreeze(V);
      V = Frozen;
    }
    return B.CreateZExtOrTrunc(V, B.getInt64Ty());
  }

  Value *addColumn(Value *Addr, int Col) {
    if (!Col)
      return Addr;
    if (Col > 0)
      return checked(Intrinsic::uadd_with_overflow, Addr, B.getInt64(Col));
    return checked(Intrinsic::usub_with_overflow, Addr,
                   B.getInt64(-int64_t(Col)));
  }

  ByteRange bounds(const RowRange &R) {
    Value *Base = B.CreatePtrToInt(R.Base, B.getInt64Ty());
    for (Value *Offset : R.Offsets) {
      Value *Delta = index(Offset);
      Value *Sum = B.CreateAdd(Base, Delta);
      Value *Negative = B.CreateICmpSLT(Delta, B.getInt64(0));
      require(B.CreateSelect(Negative, B.CreateICmpULE(Sum, Base),
                             B.CreateICmpUGE(Sum, Base)));
      Base = Sum;
    }
    Value *First = Base, *Last = Base;
    if (R.Stride) {
      Value *Stride = index(R.Stride);
      require(B.CreateICmpSGE(Stride, B.getInt64(0)));
      if (R.MinRow) {
        Value *Before = checked(Intrinsic::umul_with_overflow, Stride,
                                B.getInt64(-int64_t(R.MinRow)));
        First = checked(Intrinsic::usub_with_overflow, Base, Before);
      }
      Value *Rows = LastRow;
      if (R.MaxRow)
        Rows =
            checked(Intrinsic::uadd_with_overflow, Rows, B.getInt64(R.MaxRow));
      Value *Span = checked(Intrinsic::umul_with_overflow, Rows, Stride);
      Last = checked(Intrinsic::uadd_with_overflow, Base, Span);
    }
    First = addColumn(First, R.MinCol);
    Last = addColumn(Last, R.MaxCol);
    return {First,
            checked(Intrinsic::uadd_with_overflow, Last, index(R.Width))};
  }

public:
  RowGuard(IRBuilder<> &B, ValueToValueMapTy &Map) : B(B), Map(Map) {}

  Value *disjoint(const RowPlan &P) {
    Value *Height = index(P.Height);
    Safe = B.CreateICmpUGE(Height, B.getInt64(4));
    require(B.CreateICmpUGE(index(P.Dst.Width), B.getInt64(8)));
    LastRow = B.CreateSub(Height, B.getInt64(1));
    ByteRange Dst = bounds(P.Dst);
    SmallMapVector<Value *, ByteRange, 4> Sources;
    for (const RowRange &R : P.Sources) {
      ByteRange Src = bounds(R);
      auto [It, Inserted] = Sources.try_emplace(R.Base, Src);
      if (!Inserted) {
        ByteRange &Hull = It->second;
        Hull.Begin =
            B.CreateBinaryIntrinsic(Intrinsic::umin, Src.Begin, Hull.Begin);
        Hull.End = B.CreateBinaryIntrinsic(Intrinsic::umax, Src.End, Hull.End);
      }
    }
    for (auto [_, Src] : Sources)
      require(B.CreateOr(B.CreateICmpULE(Dst.End, Src.Begin),
                         B.CreateICmpULE(Src.End, Dst.Begin)));
    return Safe;
  }
};

void versionRows(Loop &L, const RowPlan &P) {
  BasicBlock *Pre = L.getLoopPreheader(), *Header = L.getHeader();
  Function *F = Header->getParent();
  LLVMContext &Ctx = F->getContext();
  ValueToValueMapTy Map;
  IRBuilder<> Guard(Pre->getTerminator());
  Value *Apart = RowGuard(Guard, Map).disjoint(P);

  BasicBlock *Fast = BasicBlock::Create(Ctx, "row.fast", F, Header);
  BasicBlock *Slow = BasicBlock::Create(Ctx, "row.slow", F, Header);
  SmallVector<BasicBlock *> Clones;
  for (BasicBlock *BB : L.blocks()) {
    BasicBlock *Copy = CloneBasicBlock(BB, Map, ".fast", F);
    Map[BB] = Copy;
    Clones.push_back(Copy);
  }
  remapInstructionsInBlocks(Clones, Map);

  BasicBlock *Exiting = L.getExitingBlock();
  for (PHINode &Phi : L.getExitBlock()->phis()) {
    Value *Incoming = Phi.getIncomingValueForBlock(Exiting);
    Value *Copy = Map.lookup(Incoming);
    Phi.addIncoming(Copy ? Copy : Incoming, cast<BasicBlock>(Map[Exiting]));
  }
  BasicBlock *FastHeader = cast<BasicBlock>(Map[Header]);
  FastHeader->replacePhiUsesWith(Pre, Fast);
  Header->replacePhiUsesWith(Pre, Slow);
  IRBuilder<>(Slow).CreateBr(Header);
  Guard.CreateCondBr(Apart, Fast, Slow);
  Pre->getTerminator()->eraseFromParent();

  MDBuilder MD(Ctx);
  MDNode *Domain = MD.createAnonymousAliasScopeDomain("row");
  MDNode *Scope =
      MDNode::get(Ctx, MD.createAnonymousAliasScope(Domain, "destination"));
  IRBuilder<> Entry(Fast);
  Entry.CreateNoAliasScopeDeclaration(Scope);
  Entry.CreateBr(FastHeader);
  for (StoreInst *S : P.Stores)
    cast<Instruction>(Map[S])->setMetadata(LLVMContext::MD_alias_scope, Scope);
  for (LoadInst *Load : P.Loads)
    cast<Instruction>(Map[Load])->setMetadata(LLVMContext::MD_noalias, Scope);
}

}

PreservedAnalyses dspcc::RowVersionPass::run(Function &F,
                                             FunctionAnalysisManager &AM) {
  const DataLayout &DL = F.getDataLayout();
  if (F.hasOptSize() || F.hasFnAttribute(Attribute::Cold) ||
      DL.isNonIntegralAddressSpace(0) || DL.getPointerSizeInBits(0) != 64 ||
      DL.getIndexSizeInBits(0) != 64 ||
      DL.getTypeAllocSize(Type::getInt8Ty(F.getContext())) != 1 ||
      DL.getTypeAllocSize(Type::getInt16Ty(F.getContext())) != 2)
    return PreservedAnalyses::all();
  LLVMContext &Ctx = F.getContext();
  auto *Streamer = Ctx.getMainRemarkStreamer();
  bool Save = Streamer && Streamer->matchesFilter(PassName);
  auto *Diag = Ctx.getDiagHandlerPtr();
  bool Passed = Save || Diag->isPassedOptRemarkEnabled(PassName);
  bool Missed = Save || Diag->isMissedOptRemarkEnabled(PassName);
  for (Loop *L : AM.getResult<LoopAnalysis>(F)) {
    if (!L->getLoopPreheader() || !L->getExitBlock() || L->getNumBlocks() > 3 ||
        llvm::any_of(L->blocks(), [](BasicBlock *BB) {
          return BB->hasAddressTaken() || !isa<BranchInst>(BB->getTerminator());
        }))
      continue;
    RowPlan P;
    if (const char *Reason = planRows(*L, P, AM)) {
      if (Missed)
        AM.getResult<OptimizationRemarkEmitterAnalysis>(F).emit(
            OptimizationRemarkMissed(PassName, "NotVersioned", L->getStartLoc(),
                                     L->getHeader())
            << "row loop in " << ore::NV("Function", F.getName())
            << " not versioned: " << ore::NV("Reason", Reason));
      continue;
    }
    if (Passed)
      AM.getResult<OptimizationRemarkEmitterAnalysis>(F).emit(
          versionedRemark(*L, P));
    versionRows(*L, P);
    return PreservedAnalyses::none();
  }
  return PreservedAnalyses::all();
}
