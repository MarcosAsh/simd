#include <stdint.h>

uint64_t sad_u8(const uint8_t *restrict a, const uint8_t *restrict b, int w)
{
    uint64_t sum = 0;
    for (int i = 0; i < w; i++) {
        int diff = a[i] - b[i];
        sum += diff < 0 ? -diff : diff;
    }
    return sum;
}
