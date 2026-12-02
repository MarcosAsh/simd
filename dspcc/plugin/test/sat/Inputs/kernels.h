#include <stdint.h>

void sub_sat_u8(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b,
                int width) {
  for (int i = 0; i < width; i++) {
    int d = a[i] - b[i];
    dst[i] = d < 0 ? 0 : d;
  }
}

void sub_sat_u16(uint16_t *restrict dst, const uint16_t *a, const uint16_t *b,
                 int width) {
  for (int i = 0; i < width; i++) {
    int d = a[i] - b[i];
    dst[i] = d > 0 ? d : 0;
  }
}

void bias_clip_u8(uint8_t *restrict dst, const uint8_t *src, int8_t bias,
                  int width) {
  for (int i = 0; i < width; i++) {
    int16_t x = src[i] + bias;
    dst[i] = x < 0 ? 0 : x > 255 ? 255 : x;
  }
}

void bias_clip_u8_wide(uint8_t *restrict dst, const uint8_t *src, int16_t bias,
                       int width) {
  for (int i = 0; i < width; i++) {
    int x = src[i] + bias;
    dst[i] = x < 0 ? 0 : x > 255 ? 255 : x;
  }
}

void bias_clip_u16(uint16_t *restrict dst, const uint16_t *src, int16_t bias,
                   int width) {
  for (int i = 0; i < width; i++) {
    int x = src[i] + bias;
    dst[i] = x < 0 ? 0 : x > 65535 ? 65535 : x;
  }
}

static uint8_t av_clip_uint8(int x) {
  if (x & ~255)
    return (~x) >> 31;
  return x;
}

static uint16_t av_clip_uint16(int x) {
  if (x & ~65535)
    return (~x) >> 31;
  return x;
}

void av_sub_u8(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b,
               int width) {
  for (int i = 0; i < width; i++)
    dst[i] = av_clip_uint8(a[i] - b[i]);
}

void av_sub_u16(uint16_t *restrict dst, const uint16_t *a, const uint16_t *b,
                int width) {
  for (int i = 0; i < width; i++)
    dst[i] = av_clip_uint16(a[i] - b[i]);
}

void av_bias_u8(uint8_t *restrict dst, const uint8_t *src, int8_t bias,
                int width) {
  for (int i = 0; i < width; i++)
    dst[i] = av_clip_uint8(src[i] + bias);
}

void av_bias_u16(uint16_t *restrict dst, const uint16_t *src, int16_t bias,
                 int width) {
  for (int i = 0; i < width; i++)
    dst[i] = av_clip_uint16(src[i] + bias);
}
