// RUN: %dspcc -O3 -march=x86-64-v3 -x c -c "%S/kernels.h" -o %t.opt.o -mllvm -print-before=loop-vectorize 2> %t.ll
// RUN: FileCheck %s < %t.ll
// RUN: clang -O0 -DREFERENCE -x c -c "%S/kernels.h" -o %t.ref.o
// RUN: clang -O2 "%s" %t.opt.o %t.ref.o -o %t && %t

// CHECK-LABEL: define {{.*}}@edge_offset(
// CHECK: call void @llvm.experimental.noalias.scope.decl
// CHECK-LABEL: define {{.*}}@true_motion(
// CHECK: call void @llvm.experimental.noalias.scope.decl
// CHECK-LABEL: define {{.*}}@six_tap_h(
// CHECK: call void @llvm.experimental.noalias.scope.decl
// CHECK-LABEL: define {{.*}}@six_tap_v(
// CHECK: call void @llvm.experimental.noalias.scope.decl

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void Edge(uint8_t *, ptrdiff_t, const uint8_t *, const int16_t *, int,
                  int, int, int);
typedef void Predict(uint8_t *, ptrdiff_t, const uint8_t *, const uint8_t *);
typedef void Filter(uint8_t *, ptrdiff_t, const uint8_t *, ptrdiff_t, int);
Edge edge_offset, ref_edge_offset;
Predict true_motion, ref_true_motion;
Filter six_tap_h, ref_six_tap_h, six_tap_v, ref_six_tap_v;

static int16_t actual[4096], expected[4096];

static void reset(void) {
  uint32_t seed = 27;
  for (size_t i = 0; i < sizeof(actual); ++i) {
    seed = seed * 1664525 + 1013904223;
    ((uint8_t *)actual)[i] = seed >> 24;
  }
  memcpy(expected, actual, sizeof(actual));
}

static void compare(const char *kernel, int dst, int src, int aux, int ds,
                    int ss) {
  if (!memcmp(actual, expected, sizeof(actual)))
    return;
  fprintf(stderr, "%s dst=%d src=%d aux=%d strides=(%d,%d)\n", kernel, dst, src,
          aux, ds, ss);
  exit(1);
}

static void check_edge_offset(int dst, int src, int table, int stride) {
  reset();
  for (int i = 0; i < 5; ++i)
    actual[table / 2 + i] = expected[table / 2 + i] = 13 * i - 32;
  edge_offset((uint8_t *)actual + dst, stride, (uint8_t *)actual + src,
              actual + table / 2, 32, 16, -1, 1);
  ref_edge_offset((uint8_t *)expected + dst, stride, (uint8_t *)expected + src,
                  expected + table / 2, 32, 16, -1, 1);
  compare("edge_offset", dst, src, table, stride, 64);
}

static void check_true_motion(int dst, int left, int top, int stride) {
  reset();
  true_motion((uint8_t *)actual + dst, stride, (uint8_t *)actual + left,
              (uint8_t *)actual + top);
  ref_true_motion((uint8_t *)expected + dst, stride, (uint8_t *)expected + left,
                  (uint8_t *)expected + top);
  compare("true_motion", dst, left, top, stride, 0);
}

static void check_filter(Filter *filter, Filter *ref, int dst, int src, int ds,
                         int ss) {
  reset();
  filter((uint8_t *)actual + dst, ds, (uint8_t *)actual + src, ss, 16);
  ref((uint8_t *)expected + dst, ds, (uint8_t *)expected + src, ss, 16);
  compare(filter == six_tap_h ? "six_tap_h" : "six_tap_v", dst, src, 0, ds, ss);
}

int main(void) {
  enum { Dst = 3001, Src = 6000, Table = 2000 };
  int strides[] = {-32, 0, 1, 16, 32};
  for (unsigned i = 0; i < sizeof(strides) / sizeof(strides[0]); ++i) {
    int ds = strides[i], last = 15 * ds;
    int low = Dst + (last < 0 ? last : 0);
    int high = Dst + (last > 0 ? last : 0);
    for (int overlap = -1; overlap <= 1; ++overlap) {
      check_edge_offset(Dst, high + 32 + 1 - overlap, Table, ds);
      check_edge_offset(Dst, low - (15 * 64 + 32 + 1) + overlap, Table, ds);
      check_true_motion(Dst, high + 16 - overlap, Src, ds);
      check_true_motion(Dst, low - 16 + overlap, Src, ds);
      check_true_motion(Dst, Src, high + 16 - overlap, ds);
      check_true_motion(Dst, Src, low - 16 + overlap, ds);
      for (unsigned j = 0; j < sizeof(strides) / sizeof(strides[0]); ++j) {
        int ss = strides[j];
        int first = ss < 0 ? 15 * ss : 0, end = ss > 0 ? 15 * ss : 0;
        check_filter(six_tap_h, ref_six_tap_h, Dst,
                     high + 8 - (first - 2) - overlap, ds, ss);
        check_filter(six_tap_h, ref_six_tap_h, Dst, low - (end + 11) + overlap,
                     ds, ss);
        int above = ss < 0 ? 3 * ss : -2 * ss;
        int below = ss < 0 ? -2 * ss : 3 * ss;
        check_filter(six_tap_v, ref_six_tap_v, Dst,
                     high + 8 - (first + above) - overlap, ds, ss);
        check_filter(six_tap_v, ref_six_tap_v, Dst,
                     low - (end + below + 8) + overlap, ds, ss);
        check_filter(six_tap_h, ref_six_tap_h, Dst, Dst + 1, ds, ss);
        check_filter(six_tap_v, ref_six_tap_v, Dst, Dst + 1, ds, ss);
      }
    }
    check_edge_offset(Dst, Dst + 1, Table, ds);
    check_edge_offset(Dst, Src, low - 9, ds);
    check_edge_offset(Dst, Src, (high + 31) & ~1, ds);
    check_edge_offset(Dst, Src, Dst + 1, ds);
    check_true_motion(Dst, Dst + 1, Dst + 2, ds);
  }
  return 0;
}
