#pragma once

#include <llvm/ADT/APInt.h>
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <utility>

using E = unsigned;
enum class Op {
  Const, Var, Undef, Extract, Concat, Zext, Sext, Add, Sub, Mul,
  And, Or, Xor, Shl, Lshr, Ashr, Eq, Ult, Slt, Ite
};

struct Node {
  Op op;
  unsigned bits;
  E a, b, c;
  unsigned arg;
  llvm::APInt value;
  bool operator==(const Node &) const;
  unsigned arity() const;
  E operand(unsigned i) const { return i == 0 ? a : i == 1 ? b : c; }
};

struct NodeHash {
  size_t operator()(const Node &) const;
};

struct DAG {
  std::deque<Node> nodes;
  std::unordered_map<Node, E, NodeHash> ids;
  E intern(Node node);
  E constant(const llvm::APInt &);
  E lit(unsigned bits, uint64_t value);
  E var(unsigned bits, unsigned index, uint64_t max);
  E undef(unsigned bits, unsigned index);
  unsigned width(E a) const { return nodes[a].bits; }
  bool isConst(E a) const { return nodes[a].op == Op::Const; }
  uint64_t number(E a) const { return nodes[a].value.getZExtValue(); }
  E extract(E a, unsigned low, unsigned bits);
  E concat(E hi, E lo);
  E zext(E a, unsigned bits);
  E sext(E a, unsigned bits);
  E resize(E a, unsigned bits);
  E binary(Op op, E a, E b);
  E ite(E cond, E yes, E no);
#define BV(NAME, OP) E NAME(E a, E b) { return binary(Op::OP, a, b); }
  BV(add, Add) BV(sub, Sub) BV(mul, Mul) BV(band, And) BV(bor, Or) BV(bxor, Xor)
  BV(eq, Eq) BV(ult, Ult) BV(slt, Slt)
#undef BV
  E shift(Op op, E a, unsigned k) { return binary(op, a, lit(width(a), std::min(width(a), k))); }
  E shl(E a, unsigned k) { return shift(Op::Shl, a, k); }
  E lshr(E a, unsigned k) { return shift(Op::Lshr, a, k); }
  E ashr(E a, unsigned k) { return shift(Op::Ashr, a, k); }
  E bnot(E a) { return bxor(a, constant(llvm::APInt::getAllOnes(width(a)))); }
};
