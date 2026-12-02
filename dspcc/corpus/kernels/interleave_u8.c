#include <stdint.h>

void interleave_u8(uint8_t *restrict dst, const uint8_t *restrict a,
                   const uint8_t *restrict b, int w)
{
    for (int i = 0; i < w; i++) {
        *dst++ = a[i];
        *dst++ = b[i];
    }
}
