#pragma once

#include <cstdint>
#include <memory>
#include <string>

struct Inst;

struct Image {
  explicit Image(const std::string &path);
  ~Image();
  uint64_t symbol(const std::string &name) const;
  std::string assembly(const Inst &, uint64_t pc) const;
  int byte(uint64_t addr) const;
  const Inst &decode(uint64_t pc) const;
  void reserve(uint64_t base, uint64_t size) const;

private:
  struct Impl;
  std::unique_ptr<Impl> p;
};
