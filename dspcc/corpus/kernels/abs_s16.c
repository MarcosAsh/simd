#include <stdint.h>

void abs_s16(uint16_t *restrict dst, const int16_t *restrict src, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = src[i] < 0 ? -src[i] : src[i];
}
