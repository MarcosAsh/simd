#include <stdint.h>

void absdiff_u8(uint8_t *restrict dst, const uint8_t *restrict a,
                const uint8_t *restrict b, int w)
{
    for (int i = 0; i < w; i++) {
        int diff = a[i] - b[i];
        dst[i] = diff < 0 ? -diff : diff;
    }
}
