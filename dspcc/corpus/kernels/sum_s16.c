#include <stdint.h>

int32_t sum_s16(const int16_t *restrict src, int w)
{
    uint32_t sum = 0;
    for (int i = 0; i < w; i++)
        sum += src[i];
    return (int32_t)sum;
}
