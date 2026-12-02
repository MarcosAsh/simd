#include <stdint.h>

void madd_pairs_s16(int32_t *restrict dst, const int16_t *restrict a,
                    const int16_t *restrict b, int w)
{
    for (int i = 0; i < w; i++, a += 2, b += 2)
        dst[i] = (uint32_t)(a[0] * b[0]) + (uint32_t)(a[1] * b[1]);
}
