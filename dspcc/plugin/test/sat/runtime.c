// RUN: %dspcc -O3 -march=x86-64 -ffreestanding -x c -c %S/Inputs/kernels.h -o %t.o
// RUN: clang -O0 %s %t.o -o %t
// RUN: %t

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void sub_sat_u8(uint8_t *, const uint8_t *, const uint8_t *, int);
void sub_sat_u16(uint16_t *, const uint16_t *, const uint16_t *, int);
void bias_clip_u8(uint8_t *, const uint8_t *, int8_t, int);
void bias_clip_u8_wide(uint8_t *, const uint8_t *, int16_t, int);
void bias_clip_u16(uint16_t *, const uint16_t *, int16_t, int);
void av_sub_u8(uint8_t *, const uint8_t *, const uint8_t *, int);
void av_sub_u16(uint16_t *, const uint16_t *, const uint16_t *, int);
void av_bias_u8(uint8_t *, const uint8_t *, int8_t, int);
void av_bias_u16(uint16_t *, const uint16_t *, int16_t, int);

static int clip(int x, int limit) {
  if (x < 0)
    return 0;
  if (x > limit)
    return limit;
  return x;
}

static void check(const char *kernel, int width, int x, int y, int got,
                  int expected) {
  if (got != expected) {
    fprintf(stderr, "%s width %d, operands %d and %d: got %d, expected %d\n",
            kernel, width, x, y, got, expected);
    exit(1);
  }
}

static void check_bytes(int width, int bias) {
  uint8_t a[256], b[256], sub[256], add[256], av_sub[256], av_add[256];
  for (int i = 0; i < 256; i++) {
    a[i] = i;
    b[i] = i + bias;
  }

  for (int start = 0; start < 256; start += width) {
    int n = 256 - start < width ? 256 - start : width;
    sub_sat_u8(sub, a + start, b + start, n);
    av_sub_u8(av_sub, a + start, b + start, n);
    bias_clip_u8(add, a + start, bias, n);
    av_bias_u8(av_add, a + start, bias, n);
    for (int i = 0; i < n; i++) {
      int x = a[start + i], y = b[start + i];
      int diff = clip(x - y, UINT8_MAX), sum = clip(x + bias, UINT8_MAX);
      check("sub_sat_u8", n, x, y, sub[i], diff);
      check("av_sub_u8", n, x, y, av_sub[i], diff);
      check("bias_clip_u8", n, x, bias, add[i], sum);
      check("av_bias_u8", n, x, bias, av_add[i], sum);
    }
  }
}

static uint16_t random_word(void) {
  static uint32_t state = 1;
  state = 1664525u * state + 1013904223u;
  return state >> 16;
}

static void check_words(int width, int bias) {
  uint16_t a[256], b[256], sub[256], add[256], av_sub[256], av_add[256];
  for (int i = 0; i < width; i++) {
    a[i] = random_word();
    b[i] = random_word();
  }
  if (bias % 2 == 0) {
    a[0] = bias % 4 == 0 ? 0 : UINT16_MAX;
    b[0] = UINT16_MAX - a[0];
  }

  sub_sat_u16(sub, a, b, width);
  av_sub_u16(av_sub, a, b, width);
  bias_clip_u16(add, a, bias, width);
  av_bias_u16(av_add, a, bias, width);
  for (int i = 0; i < width; i++) {
    int diff = clip(a[i] - b[i], UINT16_MAX);
    int sum = clip(a[i] + bias, UINT16_MAX);
    check("sub_sat_u16", width, a[i], b[i], sub[i], diff);
    check("av_sub_u16", width, a[i], b[i], av_sub[i], diff);
    check("bias_clip_u16", width, a[i], bias, add[i], sum);
    check("av_bias_u16", width, a[i], bias, av_add[i], sum);
  }
}

int main(void) {
  uint8_t bytes[256], result[256];
  for (int x = 0; x < 256; x++)
    bytes[x] = x;
  for (int bias = INT16_MIN; bias <= INT16_MAX; bias++) {
    int slot = (bias - INT16_MIN) % 35;
    int width = slot == 34 ? 256 : 2 * slot + 1;
    for (int start = 0; start < 256; start += width) {
      int n = 256 - start < width ? 256 - start : width;
      bias_clip_u8_wide(result, bytes + start, bias, n);
      for (int i = 0; i < n; i++)
        check("bias_clip_u8_wide", n, start + i, bias, result[i],
              clip(start + i + bias, UINT8_MAX));
    }
    check_words(width, bias);
  }
  for (int bias = INT8_MIN; bias <= INT8_MAX; bias++) {
    for (int width = 1; width <= 67; width += 2)
      check_bytes(width, bias);
    check_bytes(256, bias);
  }
  return 0;
}
