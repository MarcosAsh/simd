#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int clip10(int v) { return v < 0 ? 0 : v > 1023 ? 1023 : v; }

/* pred16x16_plane from libavcodec/h264pred_template.c, 10-bit */
static void plane_c(uint16_t *src, int stride)
{
    const uint16_t *src0 = src + 7 - stride;
    const uint16_t *src1 = src + 8 * stride - 1;
    const uint16_t *src2 = src1 - 2 * stride;
    int H = src0[1] - src0[-1], V = src1[0] - src2[0], a;
    for (int k = 2; k <= 8; k++) {
        src1 += stride; src2 -= stride;
        H += k * (src0[k] - src0[-k]);
        V += k * (src1[0] - src2[0]);
    }
    H = (5 * H + 32) >> 6;
    V = (5 * V + 32) >> 6;
    a = 16 * (src1[0] + src2[16] + 1) - 7 * (V + H);
    for (int j = 0; j < 16; j++) {
        int b = a;
        a += V;
        for (int i = 0; i < 16; i++, b += H)
            src[j * stride + i] = clip10(b >> 5);
    }
}

int main(void)
{
    static uint16_t Y[32 * 32];
    memset(Y, 0, sizeof Y);
    for (int x = 0; x < 16; x++)
        Y[15 * 32 + 16 + x] = (x >= 8) ? 1023 : 0;
    for (int y = 0; y < 16; y++)
        Y[(16 + y) * 32 + 15] = (y >= 8) ? 1023 : 0;
    plane_c(&Y[16 * 32 + 16], 32);

    static uint16_t C[16 * 16];
    memset(C, 0, sizeof C);

    for (int i = 0; i < 32 * 32; i++) {
        putchar(Y[i] & 0xff);
        putchar((Y[i] >> 8) & 0xff);
    }
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < 16 * 16; i++) {
            putchar(C[i] & 0xff);
            putchar((C[i] >> 8) & 0xff);
        }
    return 0;
}
