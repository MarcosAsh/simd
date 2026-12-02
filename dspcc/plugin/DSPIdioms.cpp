#include "llvm/ADT/SmallVector.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Transforms/Utils/Local.h"

#include "Folds.h"
#include "RowVersion.h"

using namespace llvm;
using namespace dspcc;

static cl::opt<bool> EarlyX86Averages(
    "dsp-early-x86-averages", cl::Hidden,
    cl::desc("Fold scalar x86 averages before vectorization"));

namespace {

class DSPIdiomsPass : public PassInfoMixin<DSPIdiomsPass> {
  bool Late;

public:
  DSPIdiomsPass(bool Late = false) : Late(Late) {}

  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM) {
    SmallVector<WeakTrackingVH> Dead;
    bool AllowSaturation = !F.hasFnAttribute(Attribute::StrictFP) ||
                           !F.getParent()->getTargetTriple().isAArch64();
    bool PackedAverages =
        F.getParent()->getTargetTriple().isX86() && !EarlyX86Averages;
    auto &TTI = AM.getResult<TargetIRAnalysis>(F);
    if (Late) {
      if (F.hasFnAttribute(Attribute::NoImplicitFloat))
        return PreservedAnalyses::all();
      auto Features = getTargetFeatures(F, TTI);
      for (Instruction &I : instructions(F))
        if ((AllowSaturation && foldRoundShift(I, Features)) ||
            foldSAD(I, Features) || foldByteDiff(I, Features) ||
            foldRoundedBlend(I, Features) ||
            (PackedAverages && isa<FixedVectorType>(I.getType()) &&
             TTI.isTypeLegal(I.getType()) &&
             (foldFilter3(I) || foldAvg4(I))))
          Dead.push_back(&I);
    } else {
      auto &Loops = AM.getResult<LoopAnalysis>(F);
      for (Instruction &I : instructions(F))
        if ((!PackedAverages && I.getType()->isIntegerTy(8) &&
             (foldFilter3(I) || foldAvg4(I))) ||
            foldAlphaBlend(I) ||
            (AllowSaturation &&
             (foldSaturatingAdd(I) || foldSatArith(I, Loops, TTI))))
          Dead.push_back(&I);
    }

    if (Dead.empty())
      return PreservedAnalyses::all();

    RecursivelyDeleteTriviallyDeadInstructions(Dead);
    PreservedAnalyses PA;
    PA.preserveSet<CFGAnalyses>();
    return PA;
  }
};

}

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "dsp", LLVM_VERSION_STRING,
          [](PassBuilder &PB) {
            PB.registerVectorizerStartEPCallback(
                [](FunctionPassManager &FPM, OptimizationLevel) {
                  FPM.addPass(DSPIdiomsPass());
                  FPM.addPass(RowVersionPass());
                });
            PB.registerOptimizerLastEPCallback(
                [](ModulePassManager &MPM, OptimizationLevel,
                   ThinOrFullLTOPhase Phase) {
                  if (Phase == ThinOrFullLTOPhase::ThinLTOPreLink)
                    return;
                  MPM.addPass(
                      createModuleToFunctionPassAdaptor(DSPIdiomsPass(true)));
                });
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "dsp-version") {
                    FPM.addPass(RowVersionPass());
                    return true;
                  }
                  if (Name != "dsp-idioms" && Name != "dsp-late")
                    return false;
                  FPM.addPass(DSPIdiomsPass(Name == "dsp-late"));
                  return true;
                });
          }};
}
