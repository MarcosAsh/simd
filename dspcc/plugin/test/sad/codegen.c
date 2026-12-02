// RUN: clang -x c -O3 -march=x86-64-v3 -S %s -o - | FileCheck %s --check-prefixes=X86-BASE,X86
// RUN: %dspcc -x c -O3 -march=x86-64-v3 -S %s -o - | FileCheck %s --check-prefixes=X86-SAD,X86
// RUN: clang -x c -O3 --target=aarch64-linux-gnu -ffreestanding -S %s -o - | FileCheck %s --check-prefix=ARM-BASE
// RUN: %dspcc -x c -O3 --target=aarch64-linux-gnu -ffreestanding -S %s -o - | FileCheck %s --check-prefix=ARM-SAD
// RUN: %dspcc -x c -O3 --target=aarch64-linux-gnu -march=armv8.2-a+dotprod -ffreestanding -S %s -o - | FileCheck %s --check-prefix=DOT

#include "kernels.h"

// X86-LABEL: sad_int:
// X86-BASE: vpsadbw {{.*}}%xmm
// X86-BASE: vpaddd
// X86-SAD: vpsadbw {{.*}}%ymm
// X86-SAD: vpaddq {{.*}}%ymm
// ARM-BASE-LABEL: sad_int:
// ARM-BASE: ushll
// ARM-BASE: uaddw
// ARM-SAD-LABEL: sad_int:
// ARM-SAD: uabd {{v[0-9]+}}.16b
// ARM-SAD: uaddlp {{v[0-9]+}}.8h
// ARM-SAD: uadalp {{v[0-9]+}}.8h
// ARM-SAD: uadalp {{v[0-9]+}}.4s

// DOT-LABEL: sad_int:
// DOT: movi v[[ONES:[0-9]+]].16b, #1
// DOT: uabd {{v[0-9]+}}.16b
// DOT: udot {{v[0-9]+}}.4s, {{v[0-9]+}}.16b, v[[ONES]].16b

// X86-LABEL: sad_u8:
// X86-BASE: vpmovzxbq
// X86-SAD: vpsadbw {{.*}}%xmm
// X86-SAD: vpaddq {{.*}}%xmm
// ARM-BASE-LABEL: sad_u8:
// ARM-BASE: ushll
// ARM-BASE: uaddw
// ARM-SAD-LABEL: sad_u8:
// ARM-SAD: uabd {{v[0-9]+}}.16b
// ARM-SAD: uaddlp {{v[0-9]+}}.8h
// ARM-SAD: uadalp {{v[0-9]+}}.8h
// ARM-SAD: uaddlp {{v[0-9]+}}.4s
// ARM-SAD: uadalp {{v[0-9]+}}.2d

// X86-LABEL: absdiff_u8:
// X86: vpminub {{.*}}%ymm
// X86: vpmaxub {{.*}}%ymm
// X86: vpsubb {{.*}}%ymm
// ARM-BASE-LABEL: absdiff_u8:
// ARM-BASE: uabd
// ARM-BASE: ushll
// ARM-BASE: tbl
// ARM-SAD-LABEL: absdiff_u8:
// ARM-SAD-NOT: {{ushll|tbl}}
// ARM-SAD: uabd v[[BYTES:[0-9]+]].16b
// ARM-SAD-NEXT: str q[[BYTES]],
// ARM-SAD-NOT: {{ushll|tbl}}
// ARM-SAD: uabd v[[TAIL:[0-9]+]].8b
// ARM-SAD-NEXT: st1 { v[[TAIL]].s }[0],
// ARM-SAD: .size absdiff_u8,
