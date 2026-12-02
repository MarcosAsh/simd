#include "Folds.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/Analysis/VectorUtils.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include <algorithm>
#include <cassert>
#include <memory>
#include <string>

using namespace llvm;
using namespace dspcc;

TargetFeatures dspcc::getTargetFeatures(const Function &F,
                                        const TargetTransformInfo &TTI) {
  TargetFeatures Features;
  const Triple &TT = F.getParent()->getTargetTriple();
  if (!TT.isX86() && !TT.isAArch64())
    return Features;

  unsigned Bits =
      TTI.getRegisterBitWidth(TargetTransformInfo::RGK_FixedWidthVector)
          .getFixedValue();
  if (Bits < 128 || (TT.isAArch64() && !TTI.getMinVectorRegisterBitWidth()))
    return Features;

  std::string Error;
  const Target *T = TargetRegistry::lookupTarget(TT, Error);
  if (!T)
    return Features;
  StringRef CPU = F.getFnAttribute("target-cpu").getValueAsString();
  StringRef Attrs = F.getFnAttribute("target-features").getValueAsString();
  std::unique_ptr<MCSubtargetInfo> STI(
      T->createMCSubtargetInfo(TT.str(), CPU, Attrs));
  if (TT.isX86()) {
    Features.SSSE3 = STI->checkFeatures("+ssse3");
    Features.AVX2 = STI->checkFeatures("+avx2");
    if (STI->checkFeatures("+sse2"))
      Features.SADWidth = Bits >= 256 && Features.AVX2 ? 32 : 16;
  } else {
    Features.Neon = STI->checkFeatures("+neon");
    Features.DotProd = Features.Neon && STI->checkFeatures("+dotprod");
    Features.SADWidth = Features.Neon ? 16 : 0;
  }
  return Features;
}

Value *dspcc::freezeForReuse(IRBuilder<> &Builder, Value *V) {
  return isGuaranteedNotToBeUndefOrPoison(V) ? V : Builder.CreateFreeze(V);
}

Value *dspcc::extractWordGroup(IRBuilder<> &Builder, Value *V, unsigned Start,
                               unsigned Width) {
  unsigned Lanes = cast<FixedVectorType>(V->getType())->getNumElements();
  assert(Start <= Lanes);
  if (Start == 0 && Lanes == Width)
    return V;
  unsigned Count = std::min(Lanes - Start, Width);
  return Builder.CreateShuffleVector(
      V, createSequentialMask(Start, Count, Width - Count));
}

Value *dspcc::extractLowBytes(IRBuilder<> &Builder, Value *Bytes) {
  auto *Words = FixedVectorType::get(Builder.getInt32Ty(), 2);
  Value *Pair = Builder.CreateBitCast(Builder.CreateFreeze(Bytes), Words);
  return Builder.CreateBitCast(Builder.CreateExtractElement(Pair, uint64_t(0)),
                               FixedVectorType::get(Builder.getInt8Ty(), 4));
}
