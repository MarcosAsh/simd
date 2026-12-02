// RUN: clang -O3 -march=x86-64-v3 -ffreestanding -S %s -o - | FileCheck %s --check-prefixes=FN,X86-STOCK --implicit-check-not='{{vp(add|sub)us[bw]}}'
// RUN: %dspcc -O3 -march=x86-64-v3 -ffreestanding -S %s -o - | FileCheck %s --check-prefixes=FN,X86
// RUN: clang -O3 --target=aarch64-linux-gnu -ffreestanding -S %s -o - | FileCheck %s --check-prefixes=FN,ARM-STOCK --implicit-check-not='{{uq(add|sub)|usqadd}}'
// RUN: %dspcc -O3 --target=aarch64-linux-gnu -ffreestanding -S %s -o - | FileCheck %s --check-prefixes=FN,ARM

#include "Inputs/kernels.h"

// FN-LABEL: sub_sat_u8:
// X86-STOCK: vpsubd
// X86: vpsubusb {{.*}}%ymm
// ARM-STOCK: usubl
// ARM: uqsub v{{[0-9]+}}.16b

// FN-LABEL: sub_sat_u16:
// X86-STOCK: vpsubd
// X86: vpsubusw {{.*}}%ymm
// ARM-STOCK: usubl
// ARM: uqsub v{{[0-9]+}}.8h

// FN-LABEL: bias_clip_u8:
// X86-STOCK: vpaddd
// X86: vpaddusb {{.*}}%ymm
// X86: vpsubusb {{.*}}%ymm
// ARM-STOCK: smax
// ARM: uqadd v{{[0-9]+}}.16b
// ARM: uqsub v{{[0-9]+}}.16b

// FN-LABEL: bias_clip_u8_wide:
// X86: vpaddusb {{.*}}%ymm
// X86: vpsubusb {{.*}}%ymm
// ARM: uqadd v{{[0-9]+}}.16b
// ARM: uqsub v{{[0-9]+}}.16b

// FN-LABEL: bias_clip_u16:
// X86: vpaddusw {{.*}}%ymm
// X86: vpsubusw {{.*}}%ymm
// ARM: uqadd v{{[0-9]+}}.8h
// ARM: uqsub v{{[0-9]+}}.8h

// FN-LABEL: av_sub_u8:
// X86: vpsubusb {{.*}}%ymm
// ARM: uqsub v{{[0-9]+}}.16b

// FN-LABEL: av_sub_u16:
// X86: vpsubusw {{.*}}%ymm
// ARM: uqsub v{{[0-9]+}}.8h

// FN-LABEL: av_bias_u8:
// X86: vpaddusb {{.*}}%ymm
// X86: vpsubusb {{.*}}%ymm
// ARM: uqadd v{{[0-9]+}}.16b
// ARM: uqsub v{{[0-9]+}}.16b

// FN-LABEL: av_bias_u16:
// X86: vpaddusw {{.*}}%ymm
// X86: vpsubusw {{.*}}%ymm
// ARM: uqadd v{{[0-9]+}}.8h
// ARM: uqsub v{{[0-9]+}}.8h
