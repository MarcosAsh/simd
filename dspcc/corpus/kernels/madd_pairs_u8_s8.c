#include <stdint.h>

void madd_pairs_u8_s8(int16_t *restrict dst, const uint8_t *restrict a,
                      const int8_t *restrict b, int w)
{
    for (int i = 0; i < w; i++, a += 2, b += 2) {
        int sum = a[0] * b[0] + a[1] * b[1];
        dst[i] = sum < INT16_MIN ? INT16_MIN : sum > INT16_MAX ? INT16_MAX : sum;
    }
}
