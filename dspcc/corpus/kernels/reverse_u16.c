#include <stdint.h>

void reverse_u16(uint16_t *restrict dst, const uint16_t *restrict src, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = src[w - 1 - i];
}
