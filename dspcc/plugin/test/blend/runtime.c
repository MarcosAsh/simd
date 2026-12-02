// RUN: %dspcc -O3 -march=x86-64 -x c -c "%S/kernels.h" -o %t.opt.o
// RUN: clang -O0 -DREFERENCE -x c -c "%S/kernels.h" -o %t.ref.o
// RUN: clang -O2 "%s" %t.opt.o %t.ref.o -o %t && %t

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void Filter(uint8_t *, const uint8_t *, int);
typedef void Blend(uint8_t *, const uint8_t *, const uint8_t *, const uint8_t *,
                   int);
typedef void Average(uint8_t *, const uint8_t *, const uint8_t *,
                     const uint8_t *, const uint8_t *, int);
Filter filter3_u8, ref_filter3_u8;
Blend alpha_blend_u8, ref_alpha_blend_u8;
Blend alpha_blend_shift255_u8, ref_alpha_blend_shift255_u8;
Blend alpha_blend_shift_u8, ref_alpha_blend_shift_u8;
Average avg4_round_u8, ref_avg4_round_u8;

static uint8_t actual[3 * 256 + 32], expected[sizeof(actual)];

static void compare(const char *kernel, int x, int y, int width) {
  if (memcmp(actual, expected, sizeof(actual)) == 0)
    return;
  size_t i = 0;
  while (actual[i] == expected[i])
    ++i;
  fprintf(stderr, "%s row (%d,%d), width %d, lane %zu: got %u, expected %u\n",
          kernel, x, y, width, i, (unsigned)actual[i], (unsigned)expected[i]);
  exit(1);
}

#define CHECK(kernel, width, ...)                                              \
  do {                                                                         \
    kernel(actual, __VA_ARGS__, width);                                        \
    ref_##kernel(expected, __VA_ARGS__, width);                                \
    compare(#kernel, x, y, width);                                             \
  } while (0)

static void checkRow(int x, int y, int width, int filterWidth) {
  uint8_t a[256], b[256], alpha[256], d[256], taps[3 * 256 + 2];
  for (int i = 0; i < 256; ++i) {
    taps[3 * i] = a[i] = x + i;
    taps[3 * i + 1] = b[i] = y ^ i;
    taps[3 * i + 2] = alpha[i] = i;
    d[i] = (x >> 2) + 17 * y + 91 * i;
  }
  taps[768] = taps[0];
  taps[769] = taps[1];
  memset(actual, 0xa5, sizeof(actual));
  memset(expected, 0xa5, sizeof(expected));
  CHECK(filter3_u8, filterWidth, taps);
  CHECK(alpha_blend_u8, width, a, b, alpha);
  CHECK(alpha_blend_shift255_u8, width, a, b, alpha);
  CHECK(alpha_blend_shift_u8, width, a, b, alpha);
  CHECK(avg4_round_u8, width, a, b, alpha, d);
}

int main(void) {
  for (int x = 0; x < 256; ++x)
    for (int y = 0; y < 256; ++y)
      checkRow(x, y, 256, 768);
  for (int width = 1; width <= 67; width += 2)
    checkRow(width * 17, 255 - width * 3, width, width);
  return 0;
}
