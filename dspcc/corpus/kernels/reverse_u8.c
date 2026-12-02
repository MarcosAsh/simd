#include <stdint.h>

void reverse_u8(uint8_t *restrict dst, const uint8_t *restrict src, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = src[w - 1 - i];
}
