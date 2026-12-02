#include <stdint.h>

void filter3_u8(uint8_t *restrict dst, const uint8_t *restrict src, int w)
{
    for (int i = 0; i < w; i++, src++)
        dst[i] = (src[0] + 2 * src[1] + src[2] + 2) >> 2;
}
