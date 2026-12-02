#include <stdint.h>

void mulhi_round_s16(int16_t *restrict dst, const int16_t *restrict a,
                     const int16_t *restrict b, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = (a[i] * b[i] + 0x4000) >> 15;
}
