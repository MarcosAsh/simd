#ifndef DSPCC_FOLDS_H
#define DSPCC_FOLDS_H

#include "llvm/IR/IRBuilder.h"

namespace llvm {
class LoopInfo;
class TargetTransformInfo;
}

namespace dspcc {

struct TargetFeatures {
  unsigned SADWidth = 0;
  bool SSSE3 = false;
  bool AVX2 = false;
  bool Neon = false;
  bool DotProd = false;
};

TargetFeatures getTargetFeatures(const llvm::Function &F,
                                 const llvm::TargetTransformInfo &TTI);
llvm::Value *freezeForReuse(llvm::IRBuilder<> &Builder, llvm::Value *V);
llvm::Value *extractWordGroup(llvm::IRBuilder<> &Builder, llvm::Value *V,
                              unsigned Start, unsigned Width);
llvm::Value *extractLowBytes(llvm::IRBuilder<> &Builder, llvm::Value *Bytes);

bool foldFilter3(llvm::Instruction &I);
bool foldAvg4(llvm::Instruction &I);
bool foldAlphaBlend(llvm::Instruction &I);
bool foldSaturatingAdd(llvm::Instruction &I);
bool foldSatArith(llvm::Instruction &I, const llvm::LoopInfo &Loops,
                  const llvm::TargetTransformInfo &TTI);

bool foldRoundedBlend(llvm::Instruction &I, const TargetFeatures &Features);
bool foldRoundShift(llvm::Instruction &I, const TargetFeatures &Features);
bool foldSAD(llvm::Instruction &I, const TargetFeatures &Features);
bool foldByteDiff(llvm::Instruction &I, const TargetFeatures &Features);

}

#endif
