// RUN: %dspcc -x c %S/kernels.h -O3 -fwrapv -march=x86-64 -c -o %t.opt.o
// RUN: clang -x c %S/kernels.h -O0 -fwrapv -Dsad_int=ref_int -Dsad_u8=ref_u64 -Dabsdiff_u8=ref_diff -c -o %t.ref.o
// RUN: clang %s %t.opt.o %t.ref.o -o %t && %t

#include <stdint.h>
#include <stdio.h>
#include <string.h>

int sad_int(const uint8_t *, const uint8_t *, int);
int ref_int(const uint8_t *, const uint8_t *, int);
uint64_t sad_u8(const uint8_t *, const uint8_t *, int);
uint64_t ref_u64(const uint8_t *, const uint8_t *, int);
void absdiff_u8(uint8_t *, const uint8_t *, const uint8_t *, int);
void ref_diff(uint8_t *, const uint8_t *, const uint8_t *, int);

enum { WrapLen = UINT32_MAX / UINT8_MAX + 2 };
static uint8_t a[WrapLen], b[WrapLen];
static uint8_t diff[4097], expected[4097];

static int check(const uint8_t *x, const uint8_t *y, int n) {
  diff[n] = expected[n] = 0xa5;
  ref_diff(expected, x, y, n);
  for (int i = 0; i < n; ++i)
    diff[i] = ~expected[i];
  absdiff_u8(diff, x, y, n);
  if (memcmp(diff, expected, n + 1) || sad_int(x, y, n) != ref_int(x, y, n) ||
      sad_u8(x, y, n) != ref_u64(x, y, n)) {
    fprintf(stderr, "mismatch at length %d (first bytes %u, %u)\n", n, *x, *y);
    return 1;
  }
  return 0;
}

static uint8_t random_byte(void) {
  static uint32_t state = 12345;
  state = 1664525 * state + 1013904223;
  return state >> 24;
}

int main(void) {
  for (int x = 0; x < 256; ++x) {
    memset(a, x, 64);
    for (int y = 0; y < 256; ++y) {
      memset(b, y, 64);
      if (check(a, b, 64))
        return 1;
    }
  }

  for (int i = 0; i < 4096; ++i) {
    a[i] = random_byte();
    b[i] = random_byte();
  }
  for (int n = 0; n <= 300; ++n)
    if (check(a + n % 17, b + n % 31, n))
      return 1;
  if (check(a, b, 4096))
    return 1;

  memset(a, 255, WrapLen);
  memset(b, 0, WrapLen);
  const int lengths[] = {INT32_MAX / UINT8_MAX + 1, WrapLen};
  for (unsigned i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i) {
    int n = lengths[i];
    uint64_t sum = (uint64_t)n * 255;
    if ((uint32_t)sad_int(a, b, n) != (uint32_t)sum ||
        (uint32_t)ref_int(a, b, n) != (uint32_t)sum ||
        sad_u8(a, b, n) != sum || ref_u64(a, b, n) != sum) {
      fprintf(stderr, "SAD overflow mismatch at length %d\n", n);
      return 1;
    }
  }
  return 0;
}
