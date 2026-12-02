#include <stdint.h>

void add_sat_s16(int16_t *restrict dst, const int16_t *restrict a,
                 const int16_t *restrict b, int w)
{
    for (int i = 0; i < w; i++) {
        int sum = a[i] + b[i];
        if ((sum + 0x8000U) & ~0xffffU)
            sum = (sum >> 31) ^ 0x7fff;
        dst[i] = sum;
    }
}
