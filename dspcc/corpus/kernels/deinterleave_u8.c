#include <stdint.h>

void deinterleave_u8(uint8_t *restrict a, uint8_t *restrict b,
                     const uint8_t *restrict src, int w)
{
    for (int i = 0; i < w; i++) {
        a[i] = *src++;
        b[i] = *src++;
    }
}
