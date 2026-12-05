#include "h264.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

static void check(unsigned width, std::initializer_list<std::pair<unsigned, int>> nonzero,
                  bool expected, bool secondPass = false) {
  DAG d;
  std::vector<E> coeff(width * width, d.lit(16, 0));
  for (auto [i, value] : nonzero)
    coeff.at(i) = d.lit(16, value);
  auto bounds = h264Bounds(d, coeff, width);
  auto holds = [&](const SignedBound &bound) {
    E x = bound.predicate(d);
    return d.isConst(x) && d.width(x) == 1 && d.number(x) == 1;
  };
  unsigned stages = width == 4 ? 64 : 384;
  if (bounds.size() != stages + width + 1 ||
      std::all_of(bounds.begin(), bounds.begin() + stages, holds) != expected ||
      std::all_of(bounds.begin(), bounds.end(), holds) != expected ||
      (secondPass && !std::all_of(bounds.begin() + stages / 2, bounds.begin() + stages, holds))) {
    std::fprintf(stderr, "%ux%u transform range failure at input", width, width);
    for (auto [i, value] : nonzero)
      std::fprintf(stderr, " [%u]=%d", i, value);
    std::abort();
  }
}

int main() {
  for (unsigned width : {4, 8}) {
    check(width, {{0, -32768}}, true);
    check(width, {{0, 32735}}, true);
    check(width, {{0, 32736}}, false);
  }
  // First-pass 36000 cancels to +/-30000 in the second pass.
  check(4, {{1, 18000}, {9, 18000}, {3, -6000}, {11, -6000}}, false, true);
  check(4, {{4, 18000}, {6, 18000}, {12, -6000}, {14, -6000}}, true);
  // The 8-point odd part multiplies this AC term by 1.5 before rounding.
  check(8, {{8, 21823}}, true);
  check(8, {{8, 21824}}, false);
  std::puts("PASS H.264 transform bounds");
}
