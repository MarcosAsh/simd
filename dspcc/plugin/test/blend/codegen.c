// RUN: clang -O3 -march=x86-64-v3 -S "%s" -o - | awk -f "%S/loop-counts.awk" | FileCheck "%s" --check-prefix=X86-BASE
// RUN: %dspcc -O3 -march=x86-64-v3 -S "%s" -o - | awk -f "%S/loop-counts.awk" | FileCheck "%s" --check-prefix=X86-DSP
// RUN: clang -O3 --target=aarch64-linux-gnu -ffreestanding -S "%s" -o - | awk -f "%S/loop-counts.awk" | FileCheck "%s" --check-prefix=ARM-BASE
// RUN: %dspcc -O3 --target=aarch64-linux-gnu -ffreestanding -S "%s" -o - | awk -f "%S/loop-counts.awk" | FileCheck "%s" --check-prefix=ARM-DSP

#include "kernels.h"

// X86-BASE: filter3_u8 27/32 {{.*}}vpmovzxbw {{.*}}vpsrlw
// X86-BASE: alpha_blend_u8 66/32 {{.*}}vpmaddwd {{.*}}vpmuludq
// X86-BASE: alpha_blend_shift255_u8 46/32 {{.*}}vpmaddwd {{.*}}vpaddd
// X86-BASE: alpha_blend_shift_u8 46/32 {{.*}}vpmaddwd {{.*}}vpsubd
// X86-BASE: avg4_round_u8 24/32 {{.*}}vpaddw {{.*}}vpsrlw

// ARM-BASE: filter3_u8 15/16 {{.*}}ushll {{.*}}uaddw {{.*}}rshrn
// ARM-BASE: alpha_blend_u8 51/16 {{.*}}umlal {{.*}}umull {{.*}}ushr
// ARM-BASE: alpha_blend_shift255_u8 18/16 {{.*}}ushll {{.*}}xtn {{.*}}umlal
// ARM-BASE: alpha_blend_shift_u8 16/16 {{.*}}usubw {{.*}}mul {{.*}}raddhn
// ARM-BASE: avg4_round_u8 15/16 {{.*}}uaddl {{.*}}uaddw {{.*}}rshrn

// X86-DSP: filter3_u8 13/32 {{.*}}vpxor {{.*}}vpavgb vpxor vpavgb
// X86-DSP: alpha_blend_u8 27/32 {{.*}}vpunpcklbw {{.*}}vpmullw {{.*}}vpunpckhbw {{.*}}vpmulhuw vpackuswb vmovdqu
// X86-DSP: alpha_blend_shift255_u8 28/32 {{.*}}vpmullw {{.*}}vpaddw {{.*}}vpsrlw
// X86-DSP: alpha_blend_shift_u8 23/32 {{.*}}vpsubw {{.*}}vpmullw {{.*}}vpaddb
// X86-DSP: avg4_round_u8 18/32 {{.*}}vpavgb {{.*}}vpxor {{.*}}vpavgb vpsubb

// ARM-DSP: filter3_u8 15/32 {{.*}}uhadd {{.*}}urhadd
// ARM-DSP: alpha_blend_u8 15/16 {{.*}}umull {{.*}}umlal {{.*}}urshr {{.*}}raddhn
// ARM-DSP: alpha_blend_shift255_u8 24/32 {{.*}}mvn {{.*}}umull {{.*}}umlal {{.*}}addhn
// ARM-DSP: alpha_blend_shift_u8 24/32 {{.*}}umull {{.*}}umlsl {{.*}}raddhn
// ARM-DSP: avg4_round_u8 15/16 {{.*}}uaddl {{.*}}uaddw {{.*}}rshrn
