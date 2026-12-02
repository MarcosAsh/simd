#include "../../../corpus/kernels/mulhi_round_s16.c"
#include "../../../corpus/kernels/round_shift_clip_s16_u8.c"

#define CLIP(N)                                                                \
  static void clip##N(uint8_t *restrict dst, const int16_t *restrict src,      \
                      int w) {                                                 \
    for (int i = 0; i < w; ++i) {                                              \
      int x = (src[i] + (1 << (N - 1))) >> N;                                  \
      dst[i] = x & ~255 ? (~x) >> 31 : x;                                      \
    }                                                                          \
  }

CLIP(1)
CLIP(2)
CLIP(3)
CLIP(4)
CLIP(5)
CLIP(7)
CLIP(8)

void (*const clips[])(uint8_t *, const int16_t *, int) = {
    clip1, clip2, clip3, clip4, clip5, round_shift_clip_s16_u8, clip7, clip8};

void mulhi_round_coef(int16_t *restrict dst, const int16_t *restrict src,
                      int w) {
  for (int i = 0; i < w; ++i)
    dst[i] = (src[i] * -12345 + 0x4000) >> 15;
}
