#include "normalize.h"
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using llvm::APInt;

static APInt evaluate(const Node &n, const std::vector<APInt> &values,
                      const std::vector<uint64_t> &in) {
  if (n.op == Op::Const) return n.value;
  if (n.op == Op::Var) return APInt(n.bits, in[n.arg]);
  const APInt &a = values[n.a], &b = values[n.b];
  switch (n.op) {
  case Op::Extract: return a.extractBits(n.bits, n.arg);
  case Op::Sext: return a.sext(n.bits);
  case Op::Zext: return a.zext(n.bits);
  case Op::Concat: return a.concat(b);
  case Op::Ite: return a.isZero() ? values[n.c] : b;
  case Op::Add: return a + b;
  case Op::Sub: return a - b;
  case Op::Mul: return a * b;
  case Op::And: return a & b;
  case Op::Or: return a | b;
  case Op::Xor: return a ^ b;
  case Op::Shl: return a.shl(b);
  case Op::Lshr: return a.lshr(b);
  case Op::Ashr: return a.ashr(b);
  case Op::Slt: return APInt(1, a.slt(b));
  case Op::Ult: return APInt(1, a.ult(b));
  case Op::Eq: return APInt(1, a == b);
  default: std::abort();
  }
}

static std::vector<APInt> evaluateAll(const DAG &d, const std::vector<uint64_t> &in) {
  std::vector<APInt> values;
  values.reserve(d.nodes.size());
  for (const Node &n : d.nodes)
    values.push_back(evaluate(n, values, in));
  return values;
}

static E randomExpr(DAG &d, std::mt19937 &rng, const std::vector<E> &pool) {
  auto pick = [&] { return pool[rng() % pool.size()]; };
  E a = pick(), b = pick();
  unsigned w = d.width(a), width = 1 + rng() % 64;
  auto resize = [&](E v, unsigned n) {
    return d.width(v) >= n || rng() % 2 ? d.resize(v, n) : d.sext(v, n);
  };
  unsigned shift = rng() % (w + 2);
  switch (rng() % 19) {
  case 0: return w + d.width(b) <= 128 ? d.concat(a, b) : a;
  case 1: {
    unsigned low = rng() % w;
    return d.extract(a, low, 1 + rng() % (w - low));
  }
  case 2: return resize(a, width);
  case 3: return d.shl(a, shift);
  case 4: return d.lshr(a, shift);
  case 5: return d.ashr(a, shift);
  case 6: return d.eq(a, resize(b, w));
  case 7: return d.ult(a, resize(b, w));
  case 8: return d.slt(a, resize(b, w));
  case 9: return d.ite(d.extract(pick(), 0, 1), a, resize(b, w));
  case 10: return d.bxor(a, resize(b, w));
  case 11: return d.band(a, resize(b, w));
  case 12: return d.bor(a, resize(b, w));
  case 13: return d.mul(a, d.lit(w, int(rng() % 80) - 37));
  case 14: return d.add(a, d.lit(w, rng()));
  case 15: return d.mul(a, resize(b, w));
  case 16: return d.sub(a, resize(b, w));
  default: return d.add(a, resize(b, w));
  }
}

static uint64_t constant64(std::mt19937_64 &rng) {
  switch (rng() % 6) {
  case 0: return rng() % 64;
  case 1: return uint64_t(1) << (rng() % 64);
  case 2: return (uint64_t(1) << (rng() % 64)) - 1;
  case 3: return -(rng() % 64);
  case 4: return (uint64_t(1) << (55 + rng() % 9)) + (rng() % 5) - 2;
  default: return rng();
  }
}

// Wide widths, near-2^k constants, over-wide shifts and min/max selects.
static E wideExpr(DAG &d, std::mt19937_64 &rng, const std::vector<E> &pool) {
  auto pick = [&] {
    size_t window = rng() % 2 ? std::min<size_t>(pool.size(), 12) : pool.size();
    return pool[pool.size() - 1 - rng() % window];
  };
  E a = pick(), b = pick();
  unsigned w = d.width(a);
  static const unsigned special[] = {1, 2, 8, 10, 11, 16, 17, 31, 32, 33, 59, 60, 61, 62, 63, 64};
  unsigned width = rng() % 2 ? special[rng() % 16] : 1 + rng() % 64;
  auto resize = [&](E v, unsigned n) {
    return d.width(v) >= n || rng() % 2 ? d.resize(v, n) : d.sext(v, n);
  };
  unsigned shift = rng() % 3 ? rng() % (w + 2) : (w > 2 ? w - 1 - rng() % 3 : 0);
  E c = resize(b, w);
  switch (rng() % 24) {
  case 0: return w + d.width(b) <= 128 ? d.concat(a, b) : a;
  case 1: {
    unsigned low = rng() % w;
    return d.extract(a, low, 1 + rng() % (w - low));
  }
  case 2: return resize(a, width);
  case 3: return d.shl(a, shift);
  case 4: return d.lshr(a, shift);
  case 5: return d.ashr(a, shift);
  case 6: return d.eq(a, c);
  case 7: return d.ult(a, c);
  case 8: return d.slt(a, c);
  case 9: return d.ite(d.extract(pick(), 0, 1), a, c);
  case 10: return d.ite(d.slt(a, c), a, c);
  case 11: return d.ite(d.slt(c, a), a, c);
  case 12: return d.ite(d.ult(a, c), a, c);
  case 13: return d.mul(a, d.lit(w, constant64(rng)));
  case 14: return d.add(a, d.lit(w, constant64(rng)));
  case 15: return d.mul(a, c);
  case 16: return d.sub(a, c);
  case 17: return d.sub(d.lit(w, constant64(rng)), a);
  case 18: return d.binary(Op::Shl, a, d.lit(w, rng() % 70));
  case 19: return d.binary(Op::Ashr, a, d.lit(w, rng() % 70));
  case 20: return d.binary(Op::Lshr, a, d.lit(w, rng() % 70));
  case 21: return d.add(d.ite(d.slt(a, c), a, c), d.lit(w, constant64(rng)));
  default: return d.add(a, c);
  }
}

static void boundaryExprs(DAG &d, std::vector<E> &roots) {
  E x = d.zext(roots[0], 16), y = d.zext(roots[1], 16);
  for (unsigned bias : {0, 0x7ffb, 0xfffb}) {
    E sum = d.add(d.add(x, y), d.lit(16, bias));
    E diff = d.sub(d.add(x, d.lit(16, bias)), y);
    for (E v : {sum, diff}) {
      roots.push_back(d.sext(v, 32));
      roots.push_back(d.zext(v, 32));
      roots.push_back(d.lshr(v, 2));
      roots.push_back(d.ashr(v, 2));
      roots.push_back(d.extract(v, 3, 7));
      E s = d.sext(v, 64);
      E twice = d.add(s, d.shl(s, 16));
      E four = d.add(twice, d.shl(twice, 32));
      for (unsigned k : {0, 16, 32, 48})
        roots.push_back(d.extract(four, k, 16));
    }
  }
}

static bool assumedRange() {
  DAG d;
  E x = d.sext(d.var(5, 0, 31), 12), y = d.zext(d.var(4, 1, 5), 12);
  E one = d.lit(12, 1), sum = d.add(x, y);
  E stage = d.sub(sum, d.lit(12, 3));
  Normalizer norm(d);
  norm.assumeSigned(stage, -8, 1);
  E biased = d.add(sum, one), wide = d.ashr(biased, 1);
  E narrow = d.sext(d.ashr(d.extract(biased, 0, 4), 1), 12);
  E test = d.slt(wide, d.lit(12, 3)), reduced = norm.simplify(test);
  E floor = d.ashr(d.sub(x, d.lit(12, 3)), 2);
  E other = d.sub(d.ashr(d.add(x, one), 2), one);
  if (norm.simplify(narrow) != norm.simplify(wide) || reduced != d.lit(1, 1) ||
      norm.simplify(floor) != norm.simplify(other) ||
      norm.simplify(d.ult(y, d.lit(12, 6))) != d.lit(1, 1))
    return false;

  E diff = d.sub(x, y), mask = d.lit(12, 7);
  E maskedSum = d.band(sum, mask), maskedDiff = d.band(diff, mask);
  E rs = norm.simplify(maskedSum), rd = norm.simplify(maskedDiff);
  E rn = norm.simplify(narrow), rf = norm.simplify(floor);
  bool outside = false;
  for (uint64_t a = 0; a < 32; ++a) {
    for (uint64_t b = 0; b <= 5; ++b) {
      auto v = evaluateAll(d, {a, b});
      int64_t t = v[stage].getSExtValue();
      if (t < -8 || t > 1) {
        outside |= v[narrow] != v[wide] && v[test] != v[reduced];
        continue;
      }
      if (v[narrow] != v[rn] || v[wide] != v[rn] || v[test] != v[reduced] ||
          v[floor] != v[rf] || v[other] != v[rf] ||
          v[rs] != (v[sum] & v[mask]) || v[rd] != (v[diff] & v[mask]))
        return false;
    }
  }
  return outside;
}

static bool products() {
  DAG d;
  E one = d.lit(32, 1), eight = d.lit(32, 8), zero = d.lit(32, 0);
  E x = d.add(d.zext(d.var(3, 0, 6), 32), one), y = d.add(d.zext(d.var(3, 1, 6), 32), one);
  E xy = d.mul(x, y), a = d.mul(d.sub(eight, x), d.sub(eight, y));
  E wide = d.mul(d.sext(d.sub(x, eight), 64), d.zext(y, 64));
  E either = d.bor(d.sub(x, one), y), low = d.extract(d.mul(xy, a), 0, 8);
  std::vector<E> roots{xy, a, wide, either, low, d.eq(xy, zero), d.ult(a, d.lit(32, 50)),
                       d.eq(either, zero), d.ult(either, d.lit(32, 14)), d.slt(wide, d.lit(64, 0))};
  Normalizer norm(d);
  std::vector<E> reduced;
  for (E id : roots)
    reduced.push_back(norm.simplify(id));
  for (unsigned i = 5; i < roots.size(); ++i)
    if (!d.isConst(reduced[i]) || d.number(reduced[i]) != (i != 5 && i != 7))
      return false;
  for (unsigned u = 0; u <= 6; ++u) {
    for (unsigned v = 0; v <= 6; ++v) {
      auto values = evaluateAll(d, {u, v});
      for (size_t i = 0; i < roots.size(); ++i)
        if (values[roots[i]] != values[reduced[i]])
          return false;
    }
  }
  return true;
}

// The C and NEON forms of the bilinear chroma filter must meet after expansion.
static bool bilinear() {
  DAG d;
  E x = d.add(d.zext(d.var(3, 0, 6), 32), d.lit(32, 1));
  E y = d.add(d.zext(d.var(3, 1, 6), 32), d.lit(32, 1));
  E eight = d.lit(32, 8), xy = d.mul(x, y);
  E c[] = {d.mul(d.sub(eight, x), d.sub(eight, y)), d.mul(x, d.sub(eight, y)),
           d.mul(d.sub(eight, x), y), d.mul(x, y)};
  E n[] = {d.add(d.sub(d.sub(xy, d.shl(x, 3)), d.shl(y, 3)), d.lit(32, 64)),
           d.sub(d.shl(x, 3), xy), d.sub(d.shl(y, 3), xy), xy};
  E sum32 = d.lit(32, 32), sum16 = d.lit(16, 32);
  for (unsigned i = 0; i < 4; ++i) {
    E p = d.var(8, 2 + i, 255);
    sum32 = d.add(sum32, d.mul(c[i], d.zext(p, 32)));
    sum16 = d.add(sum16, d.mul(d.zext(d.extract(n[i], 0, 8), 16), d.zext(p, 16)));
  }
  E ref = d.extract(d.ashr(sum32, 6), 0, 8), neon = d.extract(sum16, 6, 8);
  Normalizer norm(d);
  E a = norm.simplify(ref), b = norm.simplify(neon);
  if (a != b || norm.simplify(d.ult(n[0], d.lit(32, 50))) != d.lit(1, 1) ||
      norm.simplify(d.eq(n[1], d.lit(32, 0))) != d.lit(1, 0))
    return false;
  std::mt19937 rng(9157);
  for (uint64_t u = 0; u <= 6; ++u) {
    for (uint64_t v = 0; v <= 6; ++v) {
      for (unsigned t = 0; t < 40; ++t) {
        std::vector<uint64_t> in{u, v};
        for (unsigned i = 0; i < 4; ++i)
          in.push_back(t < 2 ? 255 * t : rng() & 255);
        auto values = evaluateAll(d, in);
        if (values[ref] != values[neon] || values[ref] != values[a])
          return false;
      }
    }
  }
  return true;
}

static bool exhaustive(uint64_t &checks) {
  std::mt19937 rng(246417);
  for (unsigned batch = 0; batch < 120; ++batch) {
    DAG d;
    unsigned width = 1 + rng() % 4, max = rng() % (1u << width);
    std::vector<E> roots{d.var(width, 0, max), d.var(width, 1, max)};
    for (unsigned i = 0; i < 260; ++i)
      roots.push_back(randomExpr(d, rng, roots));
    boundaryExprs(d, roots);

    Normalizer norm(d);
    std::vector<E> reduced;
    for (E id : roots)
      reduced.push_back(norm.simplify(id));
    for (uint64_t x = 0; x <= max; ++x) {
      for (uint64_t y = 0; y <= max; ++y) {
        auto values = evaluateAll(d, {x, y});
        for (size_t i = 0; i < roots.size(); ++i) {
          if (values[roots[i]] != values[reduced[i]]) {
            std::fprintf(stderr, "batch %u: node %u -> %u at (%" PRIu64 ", %" PRIu64 "), max %u\n",
                         batch, roots[i], reduced[i], x, y, max);
            return false;
          }
        }
        checks += roots.size();
      }
    }
  }
  return true;
}

static bool sampled(unsigned batches, uint64_t seed, uint64_t &checks) {
  std::mt19937_64 rng(seed);
  static const unsigned varWidths[] = {8, 10, 16, 16, 32, 5, 12};
  for (unsigned batch = 0; batch < batches; ++batch) {
    DAG d;
    unsigned width = varWidths[rng() % 7];
    uint64_t full = (uint64_t(1) << width) - 1, max;
    switch (rng() % 4) {
    case 0: max = full; break;
    case 1: max = std::min<uint64_t>(full, 1023); break;
    case 2: max = full >> 1; break;
    default: max = rng() % (full + 1); break;
    }
    unsigned vars = 2 + rng() % 3;
    std::vector<E> roots;
    for (unsigned v = 0; v < vars; ++v)
      roots.push_back(d.var(width, v, max));
    unsigned length = 50 + rng() % 300;
    for (unsigned i = 0; i < length; ++i)
      roots.push_back(wideExpr(d, rng, roots));
    Normalizer norm(d);
    std::vector<E> reduced;
    for (E id : roots)
      reduced.push_back(norm.simplify(id));
    std::vector<uint64_t> in(vars);
    for (unsigned t = 0; t < 400; ++t) {
      for (auto &x : in) {
        switch (rng() % 6) {
        case 0: x = 0; break;
        case 1: x = max; break;
        case 2: x = max ? max - 1 : 0; break;
        case 3: x = std::min<uint64_t>(max, uint64_t(1) << (rng() % width)); break;
        default: x = rng() % (max + 1); break;
        }
      }
      auto values = evaluateAll(d, in);
      for (size_t i = 0; i < roots.size(); ++i) {
        if (values[roots[i]] != values[reduced[i]]) {
          std::fprintf(stderr, "seed %" PRIu64 " batch %u: node %u -> %u, width %u max %" PRIu64 "\n",
                       seed, batch, roots[i], reduced[i], width, max);
          return false;
        }
      }
      checks += roots.size();
    }
  }
  return true;
}

struct Assumption {
  E value;
  int64_t low, high;
};

// Skip points outside the assumed bounds, where the rewrite need not hold.
static bool assumed(unsigned batches, uint64_t seed, uint64_t &checks, uint64_t &kept) {
  std::mt19937_64 rng(seed);
  static const unsigned varWidths[] = {8, 16, 16, 5, 12};
  for (unsigned batch = 0; batch < batches; ++batch) {
    DAG d;
    unsigned vars = 2 + rng() % 3;
    std::vector<uint64_t> max(vars);
    std::vector<E> roots;
    for (unsigned v = 0; v < vars; ++v) {
      unsigned width = varWidths[rng() % 5];
      uint64_t full = (uint64_t(1) << width) - 1;
      switch (rng() % 4) {
      case 0: max[v] = full; break;
      case 1: max[v] = full >> 1; break;
      default: max[v] = rng() % (full + 1); break;
      }
      uint64_t bias = rng() % 2 ? 0 : rng() & full;
      E raw = d.var(width, v, max[v]);
      roots.push_back(raw);
      roots.push_back(d.add(raw, d.lit(width, bias)));
      roots.push_back(d.sext(roots.back(), 32));
    }
    unsigned length = 40 + rng() % 200;
    for (unsigned i = 0; i < length; ++i)
      roots.push_back(wideExpr(d, rng, roots));
    auto draw = [&](std::vector<uint64_t> &in) {
      for (unsigned v = 0; v < vars; ++v)
        in[v] = rng() % 5 == 0 ? 0 : rng() % 4 == 0 ? max[v] : rng() % (max[v] + 1);
    };
    std::vector<uint64_t> start(vars);
    draw(start);
    auto first = evaluateAll(d, start);
    std::vector<Assumption> bounds;
    for (unsigned k = 1 + rng() % 6; k-- > 0;) {
      E id = roots[rng() % roots.size()];
      unsigned w = d.width(id);
      if (w > 60 || w < 2)
        continue;
      int64_t v = first[id].getSExtValue();
      int64_t smin = -(int64_t(1) << (w - 1)), smax = (int64_t(1) << (w - 1)) - 1;
      int64_t span = int64_t(rng() % (uint64_t(1) << std::min(w, 20u)));
      bounds.push_back({id, std::max(smin, v - int64_t(rng() % (span + 1))),
                        std::min(smax, v + int64_t(rng() % (span + 1)))});
    }
    // Bounds only apply to the same linear form, so derive roots from it.
    for (auto a : bounds) {
      E x = a.value;
      unsigned w = d.width(x), n = 1 + rng() % w;
      auto near = [&](int64_t v) { return d.lit(w, uint64_t(v) + rng() % 3 - 1); };
      for (E y : {d.add(x, d.lit(w, constant64(rng))), d.sub(near(a.high), x),
                  d.ashr(x, rng() % w), d.lshr(x, rng() % w), d.mul(x, d.lit(w, rng() % 9)),
                  d.sext(d.extract(x, 0, n), w), d.zext(d.extract(x, 0, n), 64),
                  d.sext(x, 64), d.slt(x, near(a.low)), d.slt(near(a.high), x),
                  d.ult(x, near(a.high)), d.eq(x, near(a.low))})
        roots.push_back(y);
      roots.push_back(d.ite(roots.back(), roots[roots.size() - 7], d.lit(w, 0)));
    }
    Normalizer norm(d);
    for (auto a : bounds)
      norm.assumeSigned(a.value, a.low, a.high);
    std::vector<E> reduced;
    for (E id : roots)
      reduced.push_back(norm.simplify(id));
    std::vector<uint64_t> in(vars);
    for (unsigned t = 0; t < 600; ++t) {
      if (t % 3 == 0) {
        in = start;
        unsigned v = rng() % vars;
        in[v] = rng() % (max[v] + 1);
      } else
        draw(in);
      auto values = evaluateAll(d, in);
      bool inside = true;
      for (auto a : bounds) {
        int64_t s = values[a.value].getSExtValue();
        inside &= s >= a.low && s <= a.high;
      }
      if (!inside)
        continue;
      ++kept;
      for (size_t i = 0; i < roots.size(); ++i) {
        if (values[roots[i]] != values[reduced[i]]) {
          std::fprintf(stderr, "seed %" PRIu64 " batch %u: node %u -> %u under assumed bounds\n",
                       seed, batch, roots[i], reduced[i]);
          return false;
        }
      }
      checks += roots.size();
    }
  }
  return true;
}

int main(int argc, char **argv) {
  unsigned batches = argc > 1 ? std::atoi(argv[1]) : 1500;
  uint64_t seed = argc > 2 ? std::strtoull(argv[2], nullptr, 0) : 1;
  if (!assumedRange() || !products() || !bilinear()) {
    std::fputs("normalizer range, product or low-bit rewrite failed\n", stderr);
    return 1;
  }
  uint64_t exact = 0, wide = 0, bounded = 0, points = 0;
  if (!exhaustive(exact) || !sampled(batches, seed, wide) ||
      !assumed(batches, seed + 1, bounded, points))
    return 1;
  std::printf("PASS normalizer (%" PRIu64 " exhaustive, %" PRIu64 " sampled, %" PRIu64
              " at %" PRIu64 " points under assumed bounds)\n", exact, wide, bounded, points);
}
