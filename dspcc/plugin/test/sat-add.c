// RUN: clang -O3 -ffreestanding -march=x86-64-v3 -S "%s" -o - | FileCheck "%s" --check-prefix=X86-BASE
// RUN: %dspcc -O3 -ffreestanding -march=x86-64-v3 -S "%s" -o - | FileCheck "%s" --check-prefix=X86-DSP
// RUN: clang -O3 -ffreestanding --target=aarch64-linux-gnu -S "%s" -o - | FileCheck "%s" --check-prefix=ARM-BASE
// RUN: %dspcc -O3 -ffreestanding --target=aarch64-linux-gnu -S "%s" -o - | FileCheck "%s" --check-prefix=ARM-DSP

#include <stdint.h>

// X86-BASE-LABEL: add_u8:
// X86-BASE: vpminud
// X86-DSP-LABEL: add_u8:
// X86-DSP: vpaddusb {{.*}}%ymm
// ARM-BASE-LABEL: add_u8:
// ARM-BASE: umin
// ARM-DSP-LABEL: add_u8:
// ARM-DSP: uqadd {{v[0-9]+}}.16b
void add_u8(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b,
            unsigned long n) {
  for (unsigned long i = 0; i < n; ++i) {
    int s = a[i] + b[i];
    dst[i] = s > 255 ? 255 : s;
  }
}

// X86-BASE-LABEL: add_u16:
// X86-BASE: vpminud
// X86-DSP-LABEL: add_u16:
// X86-DSP: vpaddusw {{.*}}%ymm
// ARM-BASE-LABEL: add_u16:
// ARM-BASE: uqxtn
// ARM-DSP-LABEL: add_u16:
// ARM-DSP: uqadd {{v[0-9]+}}.8h
void add_u16(uint16_t *restrict dst, const uint16_t *a, const uint16_t *b,
             unsigned long n) {
  for (unsigned long i = 0; i < n; ++i) {
    int s = a[i] + b[i];
    dst[i] = s > 65535 ? 65535 : s;
  }
}
