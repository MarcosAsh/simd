#include <stdint.h>

void add_sat_u8(uint8_t *restrict dst, const uint8_t *restrict a,
                const uint8_t *restrict b, int w)
{
    for (int i = 0; i < w; i++) {
        int sum = a[i] + b[i];
        dst[i] = sum > 255 ? 255 : sum;
    }
}
