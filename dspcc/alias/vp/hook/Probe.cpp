// Compile-only oracle. These four functions have no runtime guards here.
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Transforms/Scalar/EarlyCSE.h"
#include "llvm/Transforms/Scalar/LICM.h"
#include <cstdlib>

using namespace llvm;

namespace {
struct MarkCheckedAccesses : PassInfoMixin<MarkCheckedAccesses> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &) {
    StringRef N = F.getName();
    if (N != "tm_16x16_c" && N != "tm_32x32_c" &&
        N != "put_vp8_epel8_h6_c" && N != "put_vp8_epel8_v6_c")
      return PreservedAnalyses::all();
    MDBuilder MDB(F.getContext());
    MDNode *Scope = MDB.createAnonymousAliasScope(
        MDB.createAnonymousAliasScopeDomain("oracle"), "output");
    MDNode *List = MDNode::get(F.getContext(), Scope);
    for (Instruction &I : instructions(F)) {
      if (auto *S = dyn_cast<StoreInst>(&I))
        S->setMetadata(LLVMContext::MD_alias_scope, List);
      if (auto *L = dyn_cast<LoadInst>(&I))
        L->setMetadata(LLVMContext::MD_noalias, List);
    }
    return PreservedAnalyses::none();
  }
};
}

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "alias-compile-only", LLVM_VERSION_STRING,
          [](PassBuilder &PB) {
            PB.registerVectorizerStartEPCallback(
                [](FunctionPassManager &FPM, OptimizationLevel) {
                  FPM.addPass(MarkCheckedAccesses());
                  if (std::getenv("DSPCC_PROBE_CLEANUP")) {
                    FPM.addPass(EarlyCSEPass(true));
                    FPM.addPass(createFunctionToLoopPassAdaptor(
                        LICMPass(LICMOptions()), true));
                  }
                });
          }};
}
