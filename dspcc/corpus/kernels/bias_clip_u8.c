#include <stdint.h>

void bias_clip_u8(uint8_t *restrict dst, const uint8_t *restrict src,
                  int8_t bias, int w)
{
    for (int i = 0; i < w; i++) {
        int16_t x = src[i] + bias;
        dst[i] = x < 0 ? 0 : x > 255 ? 255 : x;
    }
}
