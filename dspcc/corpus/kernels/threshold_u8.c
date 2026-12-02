#include <stdint.h>

void threshold_u8(uint8_t *restrict dst, const uint8_t *restrict in,
                  const uint8_t *restrict a, const uint8_t *restrict b,
                  uint8_t thr, int w)
{
    for (int i = 0; i < w; i++)
        dst[i] = in[i] > thr ? a[i] : b[i];
}
