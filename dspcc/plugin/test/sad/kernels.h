#include <stdint.h>
#if __STDC_HOSTED__
#include <stdlib.h>
#else
#define abs(x) __builtin_abs(x)
#endif

int sad_int(const uint8_t *restrict a, const uint8_t *restrict b, int n) {
  int sum = 0;
  for (int i = 0; i < n; ++i)
    sum += abs(a[i] - b[i]);
  return sum;
}

#include "../../../corpus/kernels/sad_u8.c"
#include "../../../corpus/kernels/absdiff_u8.c"
