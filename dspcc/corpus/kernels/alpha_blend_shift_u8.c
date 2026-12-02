#include <stdint.h>

void alpha_blend_shift_u8(uint8_t *restrict dst, const uint8_t *restrict a,
                          const uint8_t *restrict b, const uint8_t *restrict alpha, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = (a[i] * alpha[i] + b[i] * (256 - alpha[i]) + 128) >> 8;
}
