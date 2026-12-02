#include <stdint.h>

void pack_s16_u8(uint8_t *restrict dst, const int16_t *restrict src, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = src[i] < 0 ? 0 : src[i] > 255 ? 255 : src[i];
}
