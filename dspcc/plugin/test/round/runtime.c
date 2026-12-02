// RUN: %dspcc -O3 -march=x86-64 -x c -c "%S/kernels.inc" -o %t.o
// RUN: clang -O0 "%s" %t.o -o %t && %t

#include <stdint.h>
#include <stdio.h>

extern void (*const clips[])(uint8_t *, const int16_t *, int);
void mulhi_round_s16(int16_t *, const int16_t *, const int16_t *, int);
void mulhi_round_coef(int16_t *, const int16_t *, int);

enum { Count = 65536, Samples = 1027 };
static int16_t b[Count], products[Count + 1];
static int16_t samples[Samples] = {-1, 0, 1};
static uint8_t clipped[Count + 1];

static int check(const int16_t *a, int w) {
  for (int n = 1; n <= 8; ++n) {
    clipped[w] = 0x5a;
    clips[n - 1](clipped, a, w);
    if (clipped[w] != 0x5a)
      return 1;
    for (int i = 0; i < w; ++i) {
      int x = (a[i] + (1 << (n - 1))) >> n;
      int expected = x < 0 ? 0 : x > 255 ? 255 : x;
      if (clipped[i] != expected) {
        fprintf(stderr, "clip(%d, %d) = %u, expected %d (width %d)\n",
                a[i], n, (unsigned)clipped[i], expected, w);
        return 1;
      }
    }
  }

  products[w] = 0x5a5a;
  mulhi_round_coef(products, a, w);
  if (products[w] != 0x5a5a)
    return 1;
  for (int i = 0; i < w; ++i) {
    int16_t expected = ((int32_t)a[i] * -12345 + 0x4000) >> 15;
    if (products[i] != expected) {
      fprintf(stderr, "mulhi(%d, -12345) = %d, expected %d\n", a[i],
              products[i], expected);
      return 1;
    }
  }

  for (int k = 0; k < Samples; ++k) {
    for (int i = 0; i < w; ++i)
      b[i] = samples[(k + i) % Samples];
    products[w] = 0x5a5a;
    mulhi_round_s16(products, a, b, w);
    if (products[w] != 0x5a5a)
      return 1;
    for (int i = 0; i < w; ++i) {
      int16_t expected = ((int32_t)a[i] * b[i] + 0x4000) >> 15;
      if (products[i] != expected) {
        fprintf(stderr, "mulhi(%d, %d) = %d, expected %d (width %d)\n",
                a[i], b[i], products[i], expected, w);
        return 1;
      }
    }
  }
  return 0;
}

int main(void) {
  static int16_t a[Count];
  for (int i = 0; i < Count; ++i)
    a[i] = INT16_MIN + (int)((40503u * i) & UINT16_MAX);
  for (int i = 3; i < Samples; ++i)
    samples[i] = INT16_MIN + (i - 3) * UINT16_MAX / (Samples - 4);
  for (int pos = 0, w = 1; pos < Count; w = w == 67 ? 1 : w + 2) {
    int n = Count - pos < w ? Count - pos : w;
    if (check(a + pos, n))
      return 1;
    pos += n;
  }
  return check(a, Count);
}
