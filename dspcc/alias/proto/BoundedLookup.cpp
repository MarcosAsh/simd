#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Transforms/Utils/Cloning.h"

using namespace llvm;
using namespace llvm::PatternMatch;

namespace {

// Match a rotated loop exiting when its zero-based counter reaches Bound.
Value *tripBound(Loop &L) {
  PHINode *IV = L.getCanonicalInductionVariable();
  BasicBlock *Latch = L.getLoopLatch();
  if (!IV || !Latch || L.getExitingBlock() != Latch)
    return nullptr;
  auto *Br = dyn_cast<BranchInst>(Latch->getTerminator());
  if (!Br || !Br->isConditional() || Br->getSuccessor(1) != L.getHeader())
    return nullptr;
  Value *Next = IV->getIncomingValueForBlock(Latch);
  Value *Bound;
  CmpPredicate P;
  if (!match(Br->getCondition(), m_ICmp(P, m_Specific(Next), m_Value(Bound))) ||
      P != ICmpInst::ICMP_EQ || !L.isLoopInvariant(Bound))
    return nullptr;
  return Bound;
}

struct ReadStream {
  LoadInst *Load;
  Value *First;
  uint64_t Step;
  SmallVector<GetElementPtrInst *, 2> Offsets;
};

struct Ranges {
  Value *Dst = nullptr;
  Value *Stride = nullptr;
  Value *Width = nullptr;
  Value *Height = nullptr;
  Value *Table = nullptr;
  unsigned TableBytes = 0;
  StoreInst *Write = nullptr;
  LoadInst *Lookup = nullptr;
  LoadInst *MapLoad = nullptr;
  SmallVector<ReadStream, 3> Reads;
};

bool findStore(StoreInst &S, Loop &Outer, Loop &Inner, Ranges &R) {
  auto *Addr = dyn_cast<GetElementPtrInst>(S.getPointerOperand());
  if (!S.isSimple() || !S.getValueOperand()->getType()->isIntegerTy(8) ||
      !Addr || !Addr->getSourceElementType()->isIntegerTy(8) ||
      Addr->getNumIndices() != 1 ||
      Addr->getOperand(1) != Inner.getCanonicalInductionVariable())
    return false;
  auto *Row = dyn_cast<PHINode>(Addr->getPointerOperand());
  if (!Row || Row->getParent() != Outer.getHeader())
    return false;
  auto *Step = dyn_cast<GetElementPtrInst>(
      Row->getIncomingValueForBlock(Outer.getLoopLatch()));
  if (!Step || Step->getNumIndices() != 1 || Step->getPointerOperand() != Row ||
      !Step->getSourceElementType()->isIntegerTy(8) ||
      !Outer.isLoopInvariant(Step->getOperand(1)) ||
      !Step->getOperand(1)->getType()->isIntegerTy(64))
    return false;
  R.Write = &S;
  R.Dst = Row->getIncomingValueForBlock(Outer.getLoopPreheader());
  R.Stride = Step->getOperand(1);
  return true;
}

// A zext of a byte from a definitive constant array bounds the i16 lookup.
// Reading past the constant array would already be undefined in the source IR.
bool findLookup(LoadInst &L, Loop &Outer, Ranges &R) {
  auto *Addr = dyn_cast<GetElementPtrInst>(L.getPointerOperand());
  if (!Addr || !L.isSimple() || !L.getType()->isIntegerTy(16) ||
      Addr->getNumIndices() != 1 || Addr->getSourceElementType() != L.getType() ||
      !Outer.isLoopInvariant(Addr->getPointerOperand()))
    return false;
  auto *Ext = dyn_cast<ZExtInst>(Addr->getOperand(1));
  if (!Ext || !Ext->getType()->isIntegerTy(64))
    return false;
  auto *Index = dyn_cast<LoadInst>(Ext->getOperand(0));
  if (!Index || !Index->isSimple() || !Index->getType()->isIntegerTy(8))
    return false;
  auto *Map = dyn_cast<GetElementPtrInst>(Index->getPointerOperand());
  if (!Map || !Map->isInBounds() || Map->getNumIndices() != 2 ||
      !match(Map->getOperand(1), m_Zero()))
    return false;
  auto *G = dyn_cast<GlobalVariable>(Map->getPointerOperand());
  if (!G || !G->isConstant() || !G->hasDefinitiveInitializer() ||
      Map->getSourceElementType() != G->getValueType())
    return false;
  auto *Bytes = dyn_cast<ConstantDataArray>(G->getInitializer());
  if (!Bytes || !Bytes->getElementType()->isIntegerTy(8) ||
      Bytes->getNumElements() > 16)
    return false;
  unsigned Max = 0;
  for (unsigned I = 0; I < Bytes->getNumElements(); ++I)
    Max = std::max(Max, unsigned(Bytes->getElementAsInteger(I)));
  R.TableBytes = 2 * (Max + 1);
  R.Table = Addr->getPointerOperand();
  R.Lookup = &L;
  R.MapLoad = Index;
  return true;
}

bool isDefinedArg(Value *V) {
  auto *Arg = dyn_cast<Argument>(V);
  return Arg && Arg->hasAttribute(Attribute::NoUndef);
}

bool findStream(LoadInst &Load, Loop &Outer, Loop &Inner, Ranges &R) {
  if (!Load.isSimple() || !Load.getType()->isIntegerTy(8))
    return false;
  auto *Addr = dyn_cast<GetElementPtrInst>(Load.getPointerOperand());
  if (!Addr || Addr->getNumIndices() != 1 ||
      !Addr->getSourceElementType()->isIntegerTy(8) ||
      Addr->getOperand(1) != Inner.getCanonicalInductionVariable())
    return false;
  ReadStream Stream{&Load, nullptr, 0, {}};
  Value *Base = Addr->getPointerOperand();
  while (auto *G = dyn_cast<GetElementPtrInst>(Base)) {
    if (G->getParent() != Outer.getHeader() || G->getNumIndices() != 1 ||
        !G->getSourceElementType()->isIntegerTy(8) ||
        !G->getOperand(1)->getType()->isIntegerTy(64) ||
        !Outer.isLoopInvariant(G->getOperand(1)))
      return false;
    Stream.Offsets.push_back(G);
    Base = G->getPointerOperand();
  }
  auto *Row = dyn_cast<PHINode>(Base);
  if (!Row || Row->getParent() != Outer.getHeader())
    return false;
  auto *Step = dyn_cast<GetElementPtrInst>(
      Row->getIncomingValueForBlock(Outer.getLoopLatch()));
  if (!Step || Step->getNumIndices() != 1 || Step->getPointerOperand() != Row ||
      !Step->getSourceElementType()->isIntegerTy(8))
    return false;
  auto *Inc = dyn_cast<ConstantInt>(Step->getOperand(1));
  if (!Inc || !Inc->getType()->isIntegerTy(64) || Inc->isNegative())
    return false;
  Stream.Step = Inc->getZExtValue();
  Stream.First = Row->getIncomingValueForBlock(Outer.getLoopPreheader());
  if (!isDefinedArg(Stream.First) || Stream.First->getType()->getPointerAddressSpace() ||
      (!R.Reads.empty() && Stream.Step != R.Reads.front().Step))
    return false;
  R.Reads.push_back(std::move(Stream));
  return true;
}

bool matchNest(Loop &Outer, Ranges &R) {
  if (Outer.getSubLoops().size() != 1 || !Outer.getLoopPreheader() ||
      !Outer.getExitBlock() || !Outer.getExitBlock()->phis().empty() ||
      !Outer.isSafeToClone())
    return false;
  Loop &Inner = *Outer.getSubLoops().front();
  if (Inner.getNumBlocks() != 1)
    return false;
  R.Width = tripBound(Inner);
  R.Height = tripBound(Outer);
  if (!R.Width || !R.Height || !Outer.isLoopInvariant(R.Width) ||
      !R.Height->getType()->isIntegerTy(32) || !R.Width->getType()->isIntegerTy(64))
    return false;
  for (BasicBlock *BB : Outer.blocks()) {
    if (BB->hasAddressTaken() || !isa<BranchInst>(BB->getTerminator()))
      return false;
    for (Instruction &I : *BB) {
      for (User *U : I.users())
        if (!isa<Instruction>(U) || !Outer.contains(cast<Instruction>(U)))
          return false;
      if (I.getMetadata(LLVMContext::MD_alias_scope) ||
          I.getMetadata(LLVMContext::MD_noalias))
        return false;
      if (auto *C = dyn_cast<CallBase>(&I))
        if (C->getIntrinsicID() != Intrinsic::ucmp)
          return false;
      if (I.mayReadOrWriteMemory() && !isa<LoadInst, StoreInst>(I))
        return false;
      if (auto *S = dyn_cast<StoreInst>(&I)) {
        if (R.Write || BB != Inner.getHeader() || !findStore(*S, Outer, Inner, R))
          return false;
      }
      if (auto *L = dyn_cast<LoadInst>(&I)) {
        if (BB != Inner.getHeader() || !L->isSimple())
          return false;
        if (!R.Lookup)
          findLookup(*L, Outer, R);
      }
    }
  }
  if (!R.Lookup || !R.Write || R.Dst->getType()->getPointerAddressSpace() != 0 ||
      R.Table->getType()->getPointerAddressSpace() != 0)
    return false;
  auto *WidthExt = dyn_cast<ZExtInst>(R.Width);
  if (!isDefinedArg(R.Dst) || !isDefinedArg(R.Table) || !isDefinedArg(R.Stride) ||
      !isDefinedArg(R.Height) || !WidthExt || !isDefinedArg(WidthExt->getOperand(0)))
    return false;
  for (Instruction &I : *Inner.getHeader()) {
    auto *L = dyn_cast<LoadInst>(&I);
    if (L && L != R.Lookup && L != R.MapLoad && !findStream(*L, Outer, Inner, R))
      return false;
  }
  if (R.Reads.size() != 3)
    return false;
  const DataLayout &DL = Outer.getHeader()->getDataLayout();
  return !DL.isNonIntegralAddressSpace(0) && DL.getPointerSizeInBits(0) == 64 &&
         DL.getIndexSizeInBits(0) == 64;
}

Value *disjoint(IRBuilder<> &B, const Ranges &R, ValueToValueMapTy &VMap) {
  Type *I64 = B.getInt64Ty();
  Value *Dst = B.CreatePtrToInt(R.Dst, I64);
  Value *Table = B.CreatePtrToInt(R.Table, I64);
  Value *Height = B.CreateZExt(R.Height, I64);
  // Drop the nneg flag on the guarded copy of the extended input.
  Value *Width = B.CreateZExt(cast<ZExtInst>(R.Width)->getOperand(0), I64);
  Value *LastRow = B.CreateSub(Height, B.getInt64(1));
  Value *Safe = B.CreateICmpSGE(R.Stride, B.getInt64(0));
  Safe = B.CreateAnd(Safe, B.CreateIsNotNull(Height));
  Safe = B.CreateAnd(Safe, B.CreateIsNotNull(Width));
  auto checked = [&](Intrinsic::ID Op, Value *A, Value *C) {
    Value *Result = B.CreateBinaryIntrinsic(Op, A, C);
    Safe = B.CreateAnd(Safe, B.CreateNot(B.CreateExtractValue(Result, 1)));
    return B.CreateExtractValue(Result, 0);
  };
  Value *Distance = checked(Intrinsic::umul_with_overflow, LastRow, R.Stride);
  Value *Last = checked(Intrinsic::uadd_with_overflow, Dst, Distance);
  Value *End = checked(Intrinsic::uadd_with_overflow, Last, Width);
  Value *TableEnd = checked(Intrinsic::uadd_with_overflow, Table,
                            B.getInt64(R.TableBytes));
  Value *Apart = B.CreateOr(B.CreateICmpULE(End, Table),
                            B.CreateICmpULE(TableEnd, Dst));
  Value *SrcMin = nullptr, *SrcMax = nullptr;
  DenseMap<Value *, Value *> Offsets;
  for (const ReadStream &Stream : R.Reads) {
    Value *Start = B.CreatePtrToInt(Stream.First, I64);
    for (GetElementPtrInst *G : reverse(Stream.Offsets)) {
      Value *Offset = G->getOperand(1);
      Value *&Stable = Offsets[Offset];
      if (!Stable)
        Stable = B.CreateFreeze(Offset);
      cast<Instruction>(VMap[G])->setOperand(1, Stable);
      Start = B.CreateAdd(Start, Stable);
    }
    SrcMin = SrcMin ? B.CreateBinaryIntrinsic(Intrinsic::umin, SrcMin, Start) : Start;
    SrcMax = SrcMax ? B.CreateBinaryIntrinsic(Intrinsic::umax, SrcMax, Start) : Start;
  }
  Value *RowSpan = checked(Intrinsic::umul_with_overflow, LastRow,
                           B.getInt64(R.Reads.front().Step));
  Value *SrcLast = checked(Intrinsic::uadd_with_overflow, SrcMax, RowSpan);
  Value *SrcEnd = checked(Intrinsic::uadd_with_overflow, SrcLast, Width);
  Value *SrcApart = B.CreateOr(B.CreateICmpULE(End, SrcMin),
                               B.CreateICmpULE(SrcEnd, Dst));
  return B.CreateAnd(Safe, B.CreateAnd(Apart, SrcApart), "ranges.disjoint");
}

void versionNest(Loop &Outer, const Ranges &R) {
  BasicBlock *Pre = Outer.getLoopPreheader();
  BasicBlock *Header = Outer.getHeader();
  Function *F = Header->getParent();
  LLVMContext &Ctx = F->getContext();
  ValueToValueMapTy VMap;
  SmallVector<BasicBlock *> FastBlocks;
  for (BasicBlock *BB : Outer.blocks()) {
    BasicBlock *Clone = CloneBasicBlock(BB, VMap, ".checked", F);
    VMap[BB] = Clone;
    FastBlocks.push_back(Clone);
  }
  remapInstructionsInBlocks(FastBlocks, VMap);
  BasicBlock *Fast = BasicBlock::Create(Ctx, "table.fast", F, Header);
  BasicBlock *Slow = BasicBlock::Create(Ctx, "table.slow", F, Header);
  BasicBlock *CheckedHeader = cast<BasicBlock>(VMap[Header]);
  CheckedHeader->replacePhiUsesWith(Pre, Fast);
  Header->replacePhiUsesWith(Pre, Slow);
  IRBuilder<>(Fast).CreateBr(CheckedHeader);
  IRBuilder<>(Slow).CreateBr(Header);
  IRBuilder<> Guard(Pre->getTerminator());
  Guard.CreateCondBr(disjoint(Guard, R, VMap), Fast, Slow);
  Pre->getTerminator()->eraseFromParent();

  MDBuilder MD(Ctx);
  auto *Domain = MD.createAnonymousAliasScopeDomain("bounded lookup");
  auto *Scope = MD.createAnonymousAliasScope(Domain, "destination");
  auto *List = MDNode::get(Ctx, Scope);
  // A fresh dynamic scope for each invocation of the guarded nest.
  IRBuilder<> InFast(Fast->getTerminator());
  InFast.CreateNoAliasScopeDeclaration(List);
  cast<Instruction>(VMap[R.Write])->setMetadata(LLVMContext::MD_alias_scope, List);
  cast<Instruction>(VMap[R.Lookup])->setMetadata(LLVMContext::MD_noalias, List);
  for (const ReadStream &Stream : R.Reads)
    cast<Instruction>(VMap[Stream.Load])->setMetadata(LLVMContext::MD_noalias, List);
}

class BoundedLookupPass : public PassInfoMixin<BoundedLookupPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM) {
    if (F.getName() != "sao_edge_filter_8")
      return PreservedAnalyses::all();
    for (Loop *Outer : AM.getResult<LoopAnalysis>(F)) {
      Ranges R;
      if (matchNest(*Outer, R)) {
        versionNest(*Outer, R);
        return PreservedAnalyses::none();
      }
    }
    return PreservedAnalyses::all();
  }
};

}
extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "bounded-lookup", LLVM_VERSION_STRING,
          [](PassBuilder &PB) {
            PB.registerVectorizerStartEPCallback(
                [](FunctionPassManager &FPM, OptimizationLevel) {
                  FPM.addPass(BoundedLookupPass());
                });
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name != "bounded-lookup")
                    return false;
                  FPM.addPass(BoundedLookupPass());
                  return true;
                });
          }};
}
