#include "expr.h"
#include <llvm/ADT/Hashing.h>
#include <cassert>
#include <limits>
#include <stdexcept>

using llvm::APInt;

unsigned Node::arity() const {
  switch (op) {
  case Op::Const: case Op::Var: case Op::Undef: return 0;
  case Op::Extract: case Op::Zext: case Op::Sext: return 1;
  case Op::Ite: return 3;
  default: return 2;
  }
}

bool Node::operator==(const Node &o) const {
  return op == o.op && bits == o.bits && a == o.a && b == o.b &&
         c == o.c && arg == o.arg && value == o.value;
}

size_t NodeHash::operator()(const Node &n) const {
  return llvm::hash_combine(unsigned(n.op), n.bits, n.a, n.b, n.c, n.arg, n.value);
}

E DAG::intern(Node node) {
  if (nodes.size() == std::numeric_limits<E>::max())
    throw std::runtime_error("expression limit exceeded");
  auto [it, inserted] = ids.emplace(node, nodes.size());
  if (inserted)
    nodes.push_back(std::move(node));
  return it->second;
}

E DAG::constant(const APInt &v) {
  return intern({Op::Const, v.getBitWidth(), 0, 0, 0, 0, v});
}

E DAG::lit(unsigned bits, uint64_t value) {
  return constant(APInt(bits, value, false, true));
}

E DAG::var(unsigned bits, unsigned index, uint64_t max) {
  return intern({Op::Var, bits, 0, 0, 0, index, APInt(bits, max)});
}

E DAG::undef(unsigned bits, unsigned index) {
  return intern({Op::Undef, bits, 0, 0, 0, index, APInt()});
}

E DAG::extract(E a, unsigned low, unsigned bits) {
  const Node &n = nodes[a];
  assert(bits && low + bits <= n.bits);
  if (bits == n.bits)
    return a;
  switch (n.op) {
  case Op::Const: return constant(n.value.extractBits(bits, low));
  case Op::Extract: return extract(n.a, n.arg + low, bits);
  case Op::Concat: {
    unsigned split = width(n.b);
    if (low >= split)
      return extract(n.a, low - split, bits);
    if (low + bits <= split)
      return extract(n.b, low, bits);
    return concat(extract(n.a, 0, low + bits - split),
                  extract(n.b, low, split - low));
  }
  case Op::Zext: case Op::Sext: {
    unsigned split = width(n.a);
    if (low >= split) {
      if (n.op == Op::Zext)
        return lit(bits, 0);
      return sext(extract(n.a, split - 1, 1), bits);
    }
    if (low + bits <= split)
      return extract(n.a, low, bits);
    E suffix = extract(n.a, low, split - low);
    return n.op == Op::Zext ? zext(suffix, bits) : sext(suffix, bits);
  }
  default: break;
  }
  return intern({Op::Extract, bits, a, 0, 0, low, APInt()});
}

E DAG::concat(E hi, E lo) {
  const Node &h = nodes[hi], &l = nodes[lo];
  unsigned bits = h.bits + l.bits;
  if (isConst(hi) && isConst(lo))
    return constant(h.value.concat(l.value));
  if (h.op == Op::Extract && l.op == Op::Extract && h.a == l.a &&
      h.arg == l.arg + l.bits)
    return extract(l.a, l.arg, bits);
  if (isConst(hi) && h.value.isZero())
    return zext(lo, bits);
  return intern({Op::Concat, bits, hi, lo, 0, 0, APInt()});
}

E DAG::zext(E a, unsigned bits) {
  const Node &n = nodes[a];
  assert(bits >= n.bits);
  if (n.bits == bits)
    return a;
  if (isConst(a))
    return constant(n.value.zext(bits));
  if (n.op == Op::Zext)
    return zext(n.a, bits);
  return intern({Op::Zext, bits, a, 0, 0, 0, APInt()});
}

E DAG::sext(E a, unsigned bits) {
  const Node &n = nodes[a];
  assert(bits >= n.bits);
  if (n.bits == bits)
    return a;
  if (isConst(a))
    return constant(n.value.sext(bits));
  if (n.op == Op::Sext)
    return sext(n.a, bits);
  if (n.op == Op::Zext)
    return zext(n.a, bits);
  return intern({Op::Sext, bits, a, 0, 0, 0, APInt()});
}

E DAG::resize(E a, unsigned bits) {
  return width(a) > bits ? extract(a, 0, bits) : zext(a, bits);
}

static APInt fold(Op op, const APInt &a, const APInt &b) {
  switch (op) {
  case Op::Add: return a + b;
  case Op::Sub: return a - b;
  case Op::Mul: return a * b;
  case Op::And: return a & b;
  case Op::Or: return a | b;
  case Op::Xor: return a ^ b;
  case Op::Shl: return a.shl(b);
  case Op::Lshr: return a.lshr(b);
  case Op::Ashr: return a.ashr(b);
  case Op::Eq: return APInt(1, a == b);
  case Op::Ult: return APInt(1, a.ult(b));
  case Op::Slt: return APInt(1, a.slt(b));
  default: llvm_unreachable("invalid binary operator");
  }
}

E DAG::binary(Op op, E a, E b) {
  unsigned bits = width(a);
  assert(width(b) == bits);
  if (isConst(a) && isConst(b))
    return constant(fold(op, nodes[a].value, nodes[b].value));
  if (op == Op::Add || op == Op::Mul || op == Op::And || op == Op::Or ||
      op == Op::Xor || op == Op::Eq) {
    if (isConst(a) || (!isConst(b) && a > b))
      std::swap(a, b);
  }
  if (a == b) {
    switch (op) {
    case Op::Eq: return lit(1, 1);
    case Op::Ult: case Op::Slt: return lit(1, 0);
    case Op::Xor: case Op::Sub: return lit(bits, 0);
    case Op::And: case Op::Or: return a;
    default: break;
    }
  }
  if (isConst(b)) {
    const auto &v = nodes[b].value;
    if (v.isZero()) {
      switch (op) {
      case Op::Add: case Op::Sub: case Op::Or: case Op::Xor:
      case Op::Shl: case Op::Ashr: case Op::Lshr: return a;
      case Op::And: case Op::Mul: return b;
      case Op::Ult: return lit(1, 0);
      default: break;
      }
    }
    if ((op == Op::Mul && v.isOne()) || (op == Op::And && v.isAllOnes()))
      return a;
    if (op == Op::And && v.isMask())
      return zext(extract(a, 0, v.popcount()), bits);
    if (op == Op::Or && v.isAllOnes())
      return b;
  }
  unsigned w = op == Op::Eq || op == Op::Ult || op == Op::Slt ? 1 : bits;
  return intern({op, w, a, b, 0, 0, APInt()});
}

E DAG::ite(E cond, E yes, E no) {
  assert(width(cond) == 1 && width(yes) == width(no));
  if (isConst(cond))
    return number(cond) ? yes : no;
  if (yes == no)
    return yes;
  return intern({Op::Ite, width(yes), cond, yes, no, 0, APInt()});
}
