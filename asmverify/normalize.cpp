#include "normalize.h"
#include <algorithm>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace {

using I = int64_t;
using Wide = __int128_t;
constexpr I Limit = (I(1) << 61) - 1;

// A form equals its bit-vector modulo 2^width. Bounds permit exact extension.
struct Form {
  I bias = 0;
  std::map<E, I> terms;
};
using Maybe = std::optional<Form>;

struct Value {
  E bv;
  Maybe form;
};

struct Range {
  I lo, hi;
};

bool fits(Wide i) { return i >= -Limit && i <= Limit; }

I quotient(I a, I b) { return a / b - (a % b < 0); }

I centered(Wide a, unsigned bits) {
  if (bits > 61)
    return I(a);
  I mod = I(1) << bits;
  I r = I(a % mod);
  if (r > mod / 2)
    r -= mod;
  if (r < -mod / 2)
    r += mod;
  return r;
}

} // namespace

struct Normalizer::Impl {
  DAG &d;
  std::unordered_map<E, Value> values;
  std::unordered_map<E, Range> atoms;
  std::map<std::map<E, I>, Range> bounds;

  explicit Impl(DAG &d) : d(d) {}

  // Product atoms and their distinct, sorted factor atoms.
  std::map<E, std::vector<E>> monomials;
  std::map<std::vector<E>, E> products;

  std::vector<E> factors(E id) const {
    auto it = monomials.find(id);
    return it == monomials.end() ? std::vector<E>{id} : it->second;
  }

  // A form multilinear in its factor atoms takes its extremes at box vertices.
  // Fixing the atoms shared by products leaves it linear in the rest.
  std::optional<Range> vertices(const Form &f) {
    std::vector<std::pair<std::vector<E>, I>> terms;
    bool poly = false;
    for (auto [id, k] : f.terms) {
      terms.push_back({factors(id), k});
      poly |= terms.back().first.size() > 1;
    }
    if (!poly)
      return {};
    std::vector<E> fixed;
    auto isFixed = [&](E t) { return std::find(fixed.begin(), fixed.end(), t) != fixed.end(); };
    while (true) {
      std::map<E, unsigned> uses;
      for (auto &[m, k] : terms)
        if (std::count_if(m.begin(), m.end(), [&](E t) { return !isFixed(t); }) > 1)
          for (E t : m)
            if (!isFixed(t)) ++uses[t];
      if (uses.empty())
        break;
      if (fixed.size() == 10)
        return {};
      fixed.push_back(std::max_element(uses.begin(), uses.end(), [](auto &a, auto &b) {
        return a.second < b.second;
      })->first);
    }
    Wide lo = 0, hi = 0;
    for (unsigned mask = 0; mask < 1u << fixed.size(); ++mask) {
      Wide bias = f.bias;
      std::map<E, Wide> linear;
      for (auto &[m, k] : terms) {
        Wide c = k;
        E free = 0;
        bool any = false;
        for (E t : m) {
          auto at = std::find(fixed.begin(), fixed.end(), t);
          if (at == fixed.end()) {
            free = t;
            any = true;
            continue;
          }
          Range r = atoms.at(t);
          c *= (mask >> (at - fixed.begin())) & 1 ? r.hi : r.lo;
          if (!fits(c))
            return {};
        }
        Wide &slot = any ? linear[free] : bias;
        slot += c;
        if (!fits(slot))
          return {};
      }
      Wide l = bias, h = bias;
      for (auto [t, c] : linear) {
        Range r = atoms.at(t);
        l += c * (c > 0 ? r.lo : r.hi);
        h += c * (c > 0 ? r.hi : r.lo);
        if (!fits(l) || !fits(h))
          return {};
      }
      lo = mask ? std::min(lo, l) : l;
      hi = mask ? std::max(hi, h) : h;
    }
    return Range{I(lo), I(hi)};
  }

  std::optional<Range> range(const Form &f) {
    Wide lo = f.bias, hi = f.bias;
    for (auto [id, k] : f.terms) {
      Range r = atoms.at(id);
      lo += Wide(k) * (k > 0 ? r.lo : r.hi);
      hi += Wide(k) * (k > 0 ? r.hi : r.lo);
      if (!fits(lo) || !fits(hi))
        return {};
    }
    if (auto v = vertices(f)) {
      lo = std::max(lo, Wide(v->lo));
      hi = std::min(hi, Wide(v->hi));
    }
    if (auto it = bounds.find(f.terms); it != bounds.end()) {
      Wide l = std::max(lo, Wide(it->second.lo) + f.bias);
      Wide h = std::min(hi, Wide(it->second.hi) + f.bias);
      if (l <= h) return Range{I(l), I(h)};
    }
    return Range{I(lo), I(hi)};
  }

  Maybe add(const Form &a, const Form &b, I scale, unsigned bits) {
    auto coefficient = [bits](Wide x) -> std::optional<I> {
      if (bits > 61 && !fits(x))
        return {};
      return centered(x, bits);
    };
    auto bias = coefficient(Wide(a.bias) + Wide(b.bias) * scale);
    if (!bias)
      return {};
    Form f = a;
    f.bias = *bias;
    for (auto [id, k] : b.terms) {
      auto term = coefficient(Wide(f.terms[id]) + Wide(k) * scale);
      if (!term)
        return {};
      if (*term)
        f.terms[id] = *term;
      else
        f.terms.erase(id);
    }
    return range(f) ? Maybe(std::move(f)) : Maybe();
  }

  E render(const Form &f, unsigned bits) {
    Range r = *range(f);
    unsigned need = std::max(llvm::APInt(64, r.lo).getSignificantBits(),
                             llvm::APInt(64, r.hi).getSignificantBits());
    unsigned outBits = bits;
    bits = std::min(bits, need);
    E v = d.lit(bits, f.bias);
    for (auto [id, k] : f.terms) {
      E term = d.resize(id, bits);
      v = d.add(v, d.mul(d.lit(bits, k), term));
    }
    return d.sext(v, outBits);
  }

  Form atom(E id, Range r) {
    auto [it, fresh] = atoms.emplace(id, r);
    if (!fresh) {
      it->second.lo = std::max(it->second.lo, r.lo);
      it->second.hi = std::min(it->second.hi, r.hi);
    }
    return Form{0, {{id, 1}}};
  }

  Maybe interpret(const Value &x, bool sign) {
    unsigned bits = d.width(x.bv);
    if (x.form) {
      Range r = *range(*x.form);
      if (bits > 61) {
        if (sign || r.lo >= 0)
          return x.form;
      } else {
        I mod = I(1) << bits, offset = sign ? mod / 2 : 0;
        I low = quotient(r.lo + offset, mod), high = quotient(r.hi + offset, mod);
        if (low == high) {
          Wide bias = Wide(x.form->bias) - Wide(low) * mod;
          if (fits(bias)) {
            Form f = *x.form;
            f.bias = I(bias);
            if (range(f))
              return f;
          }
        }
      }
    }
    if (bits > 60)
      return {};
    I mod = I(1) << bits;
    Range r = sign ? Range{-mod / 2, mod / 2 - 1} : Range{0, mod - 1};
    return atom(sign ? d.sext(x.bv, 64) : d.zext(x.bv, 64), r);
  }

  Maybe right(const Form &f, unsigned shift) {
    if (!shift)
      return f;
    if (shift > 60)
      return {};
    I div = I(1) << shift;
    I q = quotient(f.bias, div);
    Form whole{q, {}}, rem{f.bias - q * div, {}};
    for (auto [id, k] : f.terms) {
      if (k / div)
        whole.terms[id] = k / div;
      if (k % div)
        rem.terms[id] = k % div;
    }
    auto r = range(rem);
    if (!r || !range(whole))
      return {};
    I lo = quotient(r->lo, div), hi = quotient(r->hi, div);
    Form tail = lo == hi ? Form{lo, {}} : atom(d.ashr(render(rem, 64), shift), {lo, hi});
    return add(whole, tail, 1, 64);
  }

  Value finish(E fallback, Maybe f) {
    if (!f || d.width(fallback) > 64)
      return {fallback, {}};
    unsigned bits = d.width(fallback);
    f = add({}, *f, 1, bits);
    if (!f)
      return {fallback, {}};
    return {render(*f, bits), std::move(f)};
  }

  Value comparison(Op op, const Value &a, const Value &b) {
    E bv = d.binary(op, a.bv, b.bv);
    bool sign = op == Op::Slt;
    auto x = interpret(a, sign), y = interpret(b, sign);
    if (x && y) {
      if (auto diff = add(*x, *y, -1, 64)) {
        auto r = *range(*diff);
        if (op == Op::Eq && (r.lo > 0 || r.hi < 0 || (r.lo == 0 && r.hi == 0)))
          bv = d.lit(1, r.lo == 0 && r.hi == 0);
        else if (op != Op::Eq && (r.hi < 0 || r.lo >= 0))
          bv = d.lit(1, r.hi < 0);
      }
    }
    return {bv, {}};
  }

  Value choose(const Value &c, const Value &a, const Value &b) {
    if (d.isConst(c.bv))
      return d.number(c.bv) ? a : b;
    E bv = d.ite(c.bv, a.bv, b.bv);
    auto x = interpret(a, true), y = interpret(b, true);
    if (!x || !y || d.width(bv) > 64)
      return {bv, {}};
    Range ar = *range(*x), br = *range(*y);
    Range r{std::min(ar.lo, br.lo), std::max(ar.hi, br.hi)};
    const Node &pred = d.nodes[c.bv];
    if (pred.op == Op::Slt && pred.a == a.bv && pred.b == b.bv)
      r.hi = std::min(ar.hi, br.hi);
    if (pred.op == Op::Slt && pred.a == b.bv && pred.b == a.bv)
      r.lo = std::max(ar.lo, br.lo);
    return {bv, atom(d.sext(bv, 64), r)};
  }

  // The atom for a product of distinct atoms, multiplied in the fewest bits that hold it.
  std::optional<E> monomial(const std::vector<E> &m) {
    if (m.size() == 1)
      return m[0];
    if (auto it = products.find(m); it != products.end())
      return it->second;
    Wide lo = 1, hi = 1;
    for (E t : m) {
      Range r = atoms.at(t);
      Wide c[] = {lo * r.lo, lo * r.hi, hi * r.lo, hi * r.hi};
      lo = *std::min_element(c, c + 4);
      hi = *std::max_element(c, c + 4);
      if (!fits(lo) || !fits(hi))
        return {};
    }
    unsigned bits = std::max(llvm::APInt(64, I(lo)).getSignificantBits(),
                             llvm::APInt(64, I(hi)).getSignificantBits());
    E v = d.resize(m[0], bits);
    for (size_t i = 1; i < m.size(); ++i)
      v = d.mul(v, d.resize(m[i], bits));
    v = d.sext(v, 64);
    atom(v, {I(lo), I(hi)});
    monomials[v] = m;
    return products[m] = v;
  }

  // Expands a product into a sum of multilinear monomials over the factor atoms.
  Maybe expand(const Form &a, const Form &b, unsigned bits) {
    if ((a.terms.size() + 1) * (b.terms.size() + 1) > 64)
      return {};
    auto parts = [&](const Form &f) {
      std::vector<std::pair<std::vector<E>, I>> p{{{}, f.bias}};
      for (auto [id, k] : f.terms)
        p.push_back({factors(id), k});
      return p;
    };
    Form f;
    for (auto &[ma, ka] : parts(a)) {
      for (auto &[mb, kb] : parts(b)) {
        Wide k = Wide(ka) * kb;
        if (!k)
          continue;
        if (!fits(k))
          return {};
        std::vector<E> m;
        std::merge(ma.begin(), ma.end(), mb.begin(), mb.end(), std::back_inserter(m));
        if (std::adjacent_find(m.begin(), m.end()) != m.end())
          return {};
        Form term{I(k), {}};
        if (!m.empty()) {
          auto id = monomial(m);
          if (!id)
            return {};
          term = Form{0, {{*id, I(k)}}};
        }
        auto sum = add(f, term, 1, bits);
        if (!sum)
          return {};
        f = std::move(*sum);
      }
    }
    return f;
  }

  // Exact product of two bounded forms, multiplied in the fewest bits that hold it.
  Maybe product(const Form &a, const Form &b) {
    auto x = range(a), y = range(b);
    if (!x || !y)
      return {};
    Wide c[] = {Wide(x->lo) * y->lo, Wide(x->lo) * y->hi, Wide(x->hi) * y->lo, Wide(x->hi) * y->hi};
    Wide lo = *std::min_element(c, c + 4), hi = *std::max_element(c, c + 4);
    if (!fits(lo) || !fits(hi))
      return {};
    unsigned bits = std::max(llvm::APInt(64, I(lo)).getSignificantBits(),
                             llvm::APInt(64, I(hi)).getSignificantBits());
    return atom(d.sext(d.mul(render(a, bits), render(b, bits)), 64), {I(lo), I(hi)});
  }

  // For unsigned a and b, max(a, b) <= (a | b) <= a + b.
  Maybe disjunction(const Value &a, const Value &b, E bv) {
    unsigned bits = d.width(bv);
    if (bits > 60)
      return {};
    auto x = interpret(a, false), y = interpret(b, false);
    if (!x || !y)
      return {};
    Range rx = *range(*x), ry = *range(*y);
    return atom(d.zext(bv, 64), {std::max(rx.lo, ry.lo), std::min(rx.hi + ry.hi, (I(1) << bits) - 1)});
  }

  Value build(E id) {
    const Node &n = d.nodes[id];
    if (n.op == Op::Const) {
      if (n.value.isSignedIntN(62)) {
        I k = n.value.getSExtValue();
        if (fits(k))
          return {id, Form{k, {}}};
      }
      return {id, {}};
    }
    if (n.op == Op::Var && n.bits <= 60) {
      I hi = n.value.getZExtValue();
      if (n.value.isAllOnes()) {
        I half = (hi + 1) / 2;
        return {id, atom(d.sext(id, 64), {-half, half - 1})};
      }
      return {id, atom(d.zext(id, 64), {0, hi})};
    }
    if (n.op == Op::Var || n.op == Op::Undef)
      return {id, {}};
    const Value &a = values.at(n.a);
    if (n.op == Op::Extract) {
      const Node &src = d.nodes[n.a];
      if (!n.arg && (src.op == Op::Add || src.op == Op::Sub)) {
        E low = d.binary(src.op, d.extract(src.a, 0, n.bits), d.extract(src.b, 0, n.bits));
        simplify(low);
        return values.at(low);
      }
      E bv = d.extract(a.bv, n.arg, n.bits);
      return finish(bv, a.form ? right(*a.form, n.arg) : Maybe());
    }
    if (n.op == Op::Zext || n.op == Op::Sext) {
      bool sign = n.op == Op::Sext;
      E bv = sign ? d.sext(a.bv, n.bits) : d.zext(a.bv, n.bits);
      return finish(bv, interpret(a, sign));
    }
    const Value &b = values.at(n.b);
    if (n.op == Op::Ite)
      return choose(a, b, values.at(n.c));
    if (n.op == Op::Eq || n.op == Op::Slt || n.op == Op::Ult)
      return comparison(n.op, a, b);
    if (n.op == Op::Concat)
      return {d.concat(a.bv, b.bv), {}};
    E bv = d.binary(n.op, a.bv, b.bv);
    Maybe f;
    if (a.form && b.form) {
      switch (n.op) {
      case Op::Add: f = add(*a.form, *b.form, 1, n.bits); break;
      case Op::Sub: f = add(*a.form, *b.form, -1, n.bits); break;
      case Op::Mul:
        if (a.form->terms.empty())
          f = add({}, *b.form, a.form->bias, n.bits);
        else if (b.form->terms.empty())
          f = add({}, *a.form, b.form->bias, n.bits);
        else
          if (!(f = expand(*a.form, *b.form, n.bits)))
            f = product(*a.form, *b.form);
        break;
      case Op::Shl:
        if (d.isConst(b.bv) && d.nodes[b.bv].value.ult(61))
          f = add({}, *a.form, I(1) << d.number(b.bv), n.bits);
        break;
      default: break;
      }
    }
    if (n.op == Op::Or)
      f = disjunction(a, b, bv);
    if ((n.op == Op::Ashr || n.op == Op::Lshr) && d.isConst(b.bv) &&
        d.nodes[b.bv].value.ult(61))
      if (auto v = interpret(a, n.op == Op::Ashr))
        f = right(*v, d.number(b.bv));
    return finish(bv, std::move(f));
  }

  E simplify(E id) {
    std::vector<E> pending{id};
    while (!pending.empty()) {
      E cur = pending.back();
      if (!values.count(cur)) {
        const auto &n = d.nodes[cur];
        for (unsigned i = 0; i < n.arity(); ++i)
          if (!values.count(n.operand(i)))
            pending.push_back(n.operand(i));
        if (pending.back() != cur)
          continue;
        values.emplace(cur, build(cur));
      }
      pending.pop_back();
    }
    return values.at(id).bv;
  }

  void assumeSigned(E id, I low, I high) {
    simplify(id);
    auto f = interpret(values.at(id), true);
    if (!f || !fits(Wide(low) - f->bias) || !fits(Wide(high) - f->bias)) return;
    Range r{low - f->bias, high - f->bias};
    auto [it, inserted] = bounds.emplace(f->terms, r);
    if (!inserted) {
      it->second.lo = std::max(it->second.lo, r.lo);
      it->second.hi = std::min(it->second.hi, r.hi);
    }
  }
};

Normalizer::Normalizer(DAG &d) : impl(std::make_unique<Impl>(d)) {}
Normalizer::~Normalizer() = default;
E Normalizer::simplify(E id) { return impl->simplify(id); }
void Normalizer::assumeSigned(E id, int64_t lo, int64_t hi) { impl->assumeSigned(id, lo, hi); }
