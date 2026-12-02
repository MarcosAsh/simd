#include <stdint.h>

void clip_10bit(uint16_t *restrict dst, const int16_t *restrict src, int w)
{
    for (int i = 0; i < w; i++) {
        int x = src[i];
        dst[i] = x & ~1023 ? ((~x) >> 31) & 1023 : x;
    }
}
