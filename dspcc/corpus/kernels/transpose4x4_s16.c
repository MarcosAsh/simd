#include <stdint.h>

void transpose4x4_s16(int16_t *restrict dst, const int16_t *restrict src, int w)
{
    for (int i = 0; i < w; i++) {
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++)
                dst[4 * x + y] = src[4 * y + x];
        src += 16;
        dst += 16;
    }
}
