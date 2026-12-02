#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>

void ff_pred16x16_plane_neon_10(uint8_t *src, ptrdiff_t stride);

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
    for (int j = 16; j > 0; j--) {
        int b = a;
        a += V;
        for (int i = 0; i < 16; i++, b += H)
            src[i] = clip10(b >> 5);
        src += stride;
    }
}

#define W 24
static void fill(uint16_t *buf, int lo, int hi)
{
    memset(buf, 0, W * 18 * 2);
    uint16_t *src = buf + W + 1;
    for (int i = -1; i < 16; i++) {
        src[i - W]  = i >= 8 ? hi : lo;   /* top row */
        src[i * W - 1] = i >= 8 ? hi : lo; /* left column */
    }
}

int main(void)
{
    static const int cases[][2] = { {0, 1023}, {1023, 0}, {0, 512}, {0, 840} };
    int bad = 0;
    for (int c = 0; c < 4; c++) {
        _Alignas(16) uint16_t a[W * 18], b[W * 18];
        fill(a, cases[c][0], cases[c][1]);
        fill(b, cases[c][0], cases[c][1]);
        plane_c(a + W + 1, W);
        ff_pred16x16_plane_neon_10((uint8_t *)(b + W + 1), W * 2);
        int diff = 0, fx = -1, fy = -1;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                if (a[W + 1 + y * W + x] != b[W + 1 + y * W + x]) {
                    if (!diff) { fx = x; fy = y; }
                    diff++;
                }
        printf("neighbours %4d then %4d: %3d of 256 pixels differ", cases[c][0], cases[c][1], diff);
        if (diff)
            printf(", first at (%d,%d): C %d, NEON %d", fx, fy,
                   a[W + 1 + fy * W + fx], b[W + 1 + fy * W + fx]);
        printf("\n");
        bad |= diff;
    }
    return !!bad;
}
