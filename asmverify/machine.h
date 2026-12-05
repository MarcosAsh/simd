#pragma once

#include "expr.h"
#include <llvm/ADT/StringRef.h>
#include <llvm/MC/MCInst.h>
#include <llvm/MC/MCRegisterInfo.h>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct Image;

struct Inst {
  llvm::MCInst mc;
  llvm::StringRef op;
  const llvm::MCRegisterInfo *mri;
  llvm::StringRef reg(unsigned i) const { return mri->getName(mc.getOperand(i).getReg()); }
  int64_t imm(unsigned i) const { return mc.getOperand(i).getImm(); }
};

struct Machine {
  DAG &d;
  const Image &image;
  uint64_t pc, next;
  std::array<E, 31> x;
  E sp, n, z, c, v;
  std::array<E, 32> vec;
  std::vector<E> buffer, block, source;
  std::map<uint64_t, E> stack;
  std::function<E(E)> simplify;

  Machine(DAG &, const Image &, const std::vector<E> &, size_t dstCount, uint64_t off, int64_t stride);
  E read(llvm::StringRef reg);
  void write(llvm::StringRef reg, E value);
  uint64_t address(E value) const;
  E load(uint64_t addr, unsigned bits);
  void store(uint64_t addr, E value);
  void run(const std::string &symbol);
  void attachSource(const std::vector<E> &bytes, uint64_t off, int64_t stride);
  void argument(llvm::StringRef reg, E value);
  E decide(E value) const;
  [[noreturn]] void error(const std::string &message) const;
};

bool scalar(Machine &, const Inst &);
bool neon(Machine &, const Inst &);
