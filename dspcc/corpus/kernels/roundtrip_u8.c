#include <stdint.h>

void roundtrip_u8(uint8_t *restrict dst, const uint8_t *restrict src, int w)
{
    for (int i = 0; i < w; i++) {
        int16_t x = src[i];
        dst[i] = x < 0 ? 0 : x > 255 ? 255 : x;
    }
}
