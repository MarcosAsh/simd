#include <arm_neon.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
  const int16x8_t first = {-32768, -32767, -32766, -32765,
                           -32764, -32763, -32762, -32761};
  for (int coef = INT16_MIN + 1; coef <= INT16_MAX; ++coef) {
    int16x8_t x = first;
    uint16x8_t equal = vdupq_n_u16(UINT16_MAX);
    for (int i = 0; i < 65536; i += 8) {
      int32x4_t lo = vmull_n_s16(vget_low_s16(x), coef);
      int32x4_t hi = vmull_high_n_s16(x, coef);
      int16x8_t ref = vrshrn_high_n_s32(vrshrn_n_s32(lo, 15), hi, 15);
      int16x8_t result = vqrdmulhq_n_s16(x, coef);
      equal = vandq_u16(equal, vceqq_s16(ref, result));
      x = vaddq_s16(x, vdupq_n_s16(8));
    }
    if (!vminvq_u16(equal)) {
      fprintf(stderr, "sqrdmulh mismatch for coefficient %d\n", coef);
      return 1;
    }
  }
  return 0;
}
