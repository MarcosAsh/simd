// RUN: %dspcc -O3 --target=aarch64-linux-gnu -ffreestanding -S %s -o - | FileCheck %s --implicit-check-not='{{uqadd|uqsub|usqadd}}'

#include <stdint.h>

#pragma STDC FENV_ACCESS ON

extern void set_env(uint64_t) __asm__("llvm.set.fpenv.i64");
extern uint64_t get_env(void) __asm__("llvm.get.fpenv.i64");

#define KERNEL(name, expr)                                                     \
  uint64_t name(uint8_t *restrict out, const uint8_t *a, const uint8_t *b,     \
                int8_t bias, unsigned n) {                                     \
    set_env(0);                                                                \
    for (unsigned i = 0; i < n; ++i) {                                         \
      int x = (expr);                                                          \
      out[i] = x < 0 ? 0 : x > 255 ? 255 : x;                                  \
    }                                                                          \
    return get_env();                                                          \
  }

// CHECK-LABEL: add:
// CHECK: bl fegetenv
KERNEL(add, a[i] + b[i])

// CHECK-LABEL: sub:
// CHECK: bl fegetenv
KERNEL(sub, a[i] - b[i])

// CHECK-LABEL: clip:
// CHECK: bl fegetenv
KERNEL(clip, a[i] + bias)
