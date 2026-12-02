// RUN: %dspcc -O3 -ffreestanding --target=x86_64-linux-gnu -march=x86-64-v3 -S "%s" -o - | FileCheck "%s" --check-prefix=AVX2
// RUN: %dspcc -O3 -ffreestanding --target=x86_64-linux-gnu -mssse3 -mno-avx -mllvm -force-vector-width=16 -mllvm -force-vector-interleave=1 -S "%s" -o - | FileCheck "%s" --check-prefix=SSSE3
// RUN: %dspcc -O3 -ffreestanding --target=aarch64-linux-gnu -S "%s" -o - | FileCheck "%s" --check-prefix=NEON

#include "kernels.inc"

// AVX2-LABEL: mulhi_round_s16:
// AVX2: vpmulhrsw {{.*}}%ymm
// SSSE3-LABEL: mulhi_round_s16:
// SSSE3-COUNT-2: pmulhrsw {{.*}}%xmm
// NEON-LABEL: mulhi_round_s16:
// NEON-NOT: sqrdmulh
// NEON-DAG: smull {{v[0-9]+}}.4s
// NEON-DAG: smull2 {{v[0-9]+}}.4s
// NEON-DAG: rshrn {{v[0-9]+}}.4h, {{v[0-9]+}}.4s, #15
// NEON-DAG: rshrn2 {{v[0-9]+}}.8h, {{v[0-9]+}}.4s, #15
// NEON-NOT: sqrdmulh

// AVX2-LABEL: round_shift_clip_s16_u8:
// AVX2: vpmulhrsw {{.*}}%ymm
// AVX2: vpackuswb
// SSSE3-LABEL: round_shift_clip_s16_u8:
// SSSE3-COUNT-2: pmulhrsw {{.*}}%xmm
// NEON-LABEL: round_shift_clip_s16_u8:
// NEON: sqrshrun {{v[0-9]+}}.8b, {{v[0-9]+}}.8h, #6
// NEON: sqrshrun2 {{v[0-9]+}}.16b, {{v[0-9]+}}.8h, #6
// NEON: sqrshrun {{v[0-9]+}}.8b, {{v[0-9]+}}.8h, #6
// NEON-NOT: zip1
// NEON-NOT: xtn
// NEON: {{st1|str}}

// AVX2-LABEL: clip1:
// AVX2-NOT: .Lfunc_end
// AVX2: vpmulhrsw {{.*}}%ymm
// NEON-LABEL: clip1:
// NEON: sqrshrun {{.*}}, #1
// AVX2-LABEL: clip8:
// AVX2: vpmulhrsw {{.*}}%ymm
// NEON-LABEL: clip8:
// NEON: sqrshrun {{.*}}, #8

// AVX2-LABEL: mulhi_round_coef:
// AVX2: vpmulhrsw {{.*}}%ymm
// SSSE3-LABEL: mulhi_round_coef:
// SSSE3-COUNT-2: pmulhrsw {{.*}}%xmm
// NEON-LABEL: mulhi_round_coef:
// NEON: sqrdmulh {{v[0-9]+}}.8h
