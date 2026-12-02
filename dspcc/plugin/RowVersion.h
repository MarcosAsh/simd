#ifndef DSPCC_ROWVERSION_H
#define DSPCC_ROWVERSION_H

#include "llvm/IR/PassManager.h"

namespace dspcc {

class RowVersionPass : public llvm::PassInfoMixin<RowVersionPass> {
public:
  llvm::PreservedAnalyses run(llvm::Function &F,
                              llvm::FunctionAnalysisManager &AM);
};

}

#endif
