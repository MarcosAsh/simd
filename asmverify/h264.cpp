#include "h264.h"
#include <array>
#include <stdexcept>

namespace {

using Line = std::array<E, 8>;

struct Transform {
  DAG &d;
  unsigned width;
  std::vector<SignedBound> bounds;

  void check(const Line &v, bool last = false) {
    for (unsigned j = 0; j < width; j++)
      bounds.push_back({v[j], -32768, last ? 32735 : 32767});
  }

  Line four(const Line &v) {
    Line e{d.add(v[0], v[2]), d.sub(v[0], v[2]),
           d.sub(d.ashr(v[1], 1), v[3]), d.add(v[1], d.ashr(v[3], 1))};
    check(e);
    return {d.add(e[0], e[3]), d.add(e[1], e[2]), d.sub(e[1], e[2]), d.sub(e[0], e[3])};
  }

  Line eight(const Line &v) {
    Line e;
    e[0] = d.add(v[0], v[4]);
    e[1] = d.sub(d.sub(d.sub(v[5], v[3]), v[7]), d.ashr(v[7], 1));
    e[2] = d.sub(v[0], v[4]);
    e[3] = d.sub(d.sub(d.add(v[1], v[7]), v[3]), d.ashr(v[3], 1));
    e[4] = d.sub(d.ashr(v[2], 1), v[6]);
    e[5] = d.add(d.add(d.sub(v[7], v[1]), v[5]), d.ashr(v[5], 1));
    e[6] = d.add(v[2], d.ashr(v[6], 1));
    e[7] = d.add(d.add(d.add(v[3], v[5]), v[1]), d.ashr(v[1], 1));
    check(e);

    Line f{d.add(e[0], e[6]), d.add(e[1], d.ashr(e[7], 2)),
           d.add(e[2], e[4]), d.add(e[3], d.ashr(e[5], 2)),
           d.sub(e[2], e[4]), d.sub(d.ashr(e[3], 2), e[5]),
           d.sub(e[0], e[6]), d.sub(e[7], d.ashr(e[1], 2))};
    check(f);
    return {d.add(f[0], f[7]), d.add(f[2], f[5]), d.add(f[4], f[3]), d.add(f[6], f[1]),
            d.sub(f[6], f[1]), d.sub(f[4], f[3]), d.sub(f[2], f[5]), d.sub(f[0], f[7])};
  }
};

} // namespace

E SignedBound::predicate(DAG &d) const {
  return d.bnot(d.bor(d.slt(value, d.lit(32, low)), d.slt(d.lit(32, high), value)));
}

// H.264 8.5.12.2 and 8.5.13.2 limits on each named intermediate, with FFmpeg's +32
// rounding headroom on the final values, which is narrower than the standard.
std::vector<SignedBound> h264Bounds(DAG &d, const std::vector<E> &coeff, unsigned width) {
  if ((width != 4 && width != 8) || coeff.size() != width * width)
    throw std::invalid_argument("expected a 4x4 or 8x8 coefficient block");
  auto block = coeff;
  for (E &x : block) {
    if (d.width(x) != 16)
      throw std::invalid_argument("expected 16-bit transform coefficients");
    x = d.sext(x, 32);
  }

  Transform t{d, width, {}};
  E dc = block[0];
  Line first{};
  for (unsigned pass = 0; pass < 2; pass++) {
    for (unsigned i = 0; i < width; i++) {
      // FFmpeg stores the scaled coefficients transposed.
      unsigned start = pass ? i * width : i, stride = pass ? 1 : width;
      Line v{};
      for (unsigned j = 0; j < width; j++)
        v[j] = block[start + j * stride];
      v = width == 4 ? t.four(v) : t.eight(v);
      t.check(v, pass == 1);
      if (pass == 0 && i == 0)
        first = v;
      for (unsigned j = 0; j < width; j++)
        block[start + j * stride] = v[j];
    }
  }
  // Paired butterfly outputs cancel the AC terms: input[0] is the mean output.
  t.check(first, true);
  t.bounds.push_back({dc, -32768, 32735});
  return t.bounds;
}
