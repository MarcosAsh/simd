#include <stdint.h>

void round_shift_clip_s16_u8(uint8_t *restrict dst, const int16_t *restrict src,
                             int w)
{
    for (int i = 0; i < w; i++) {
        int x = (src[i] + 32) >> 6;
        dst[i] = x & ~255 ? (~x) >> 31 : x;
    }
}
