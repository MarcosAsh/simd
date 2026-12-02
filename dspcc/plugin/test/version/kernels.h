#include <stddef.h>
#include <stdint.h>

#ifdef REFERENCE
#define NAME(f) ref_##f
#else
#define NAME(f) f
#endif

void NAME(edge_offset)(uint8_t *dst, ptrdiff_t stride, const uint8_t *src,
                       const int16_t *offset, int width, int height, int a,
                       int b) {
  static const uint8_t classes[] = {1, 2, 0, 3, 4};
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      int p = src[x], l = src[x + a], r = src[x + b];
      int c = 2 + (p > l) - (p < l) + (p > r) - (p < r);
      int value = p + offset[classes[c]];
      dst[x] = value < 0 ? 0 : value > 255 ? 255 : value;
    }
    src += 64;
    dst += stride;
  }
}

void NAME(true_motion)(uint8_t *dst, ptrdiff_t stride, const uint8_t *left,
                       const uint8_t *top) {
  int corner = top[-1];
  for (int y = 0; y < 16; ++y) {
    int delta = left[15 - y] - corner;
#pragma clang loop unroll(full)
    for (int x = 0; x < 16; ++x)
      dst[x] = top[x] + delta;
    dst += stride;
  }
}

__attribute__((always_inline)) static inline void
taps(uint8_t *dst, ptrdiff_t ds, const uint8_t *src, ptrdiff_t ss, int height,
     ptrdiff_t step) {
  if (height <= 0)
    return;
  int weight = 1 + (src[0] & 7);
  for (int y = 0; y < height; ++y) {
#pragma clang loop unroll(full)
    for (int x = 0; x < 8; ++x)
      dst[x] =
          (src[x - 2 * step] + 3 * src[x - step] + weight * src[x] +
           7 * src[x + step] + 3 * src[x + 2 * step] + src[x + 3 * step]) >>
          4;
    src += ss;
    dst += ds;
  }
}

void NAME(six_tap_h)(uint8_t *dst, ptrdiff_t ds, const uint8_t *src,
                     ptrdiff_t ss, int height) {
  taps(dst, ds, src, ss, height, 1);
}

void NAME(six_tap_v)(uint8_t *dst, ptrdiff_t ds, const uint8_t *src,
                     ptrdiff_t ss, int height) {
  taps(dst, ds, src, ss, height, ss);
}
