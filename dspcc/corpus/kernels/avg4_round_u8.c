#include <stdint.h>

void avg4_round_u8(uint8_t *restrict dst, const uint8_t *restrict a,
                   const uint8_t *restrict b, const uint8_t *restrict c,
                   const uint8_t *restrict d, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = (a[i] + b[i] + c[i] + d[i] + 2) >> 2;
}
