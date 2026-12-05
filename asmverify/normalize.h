#pragma once

#include "expr.h"
#include <memory>

class Normalizer {
public:
  explicit Normalizer(DAG &dag);
  ~Normalizer();
  E simplify(E value);
  void assumeSigned(E value, int64_t low, int64_t high);

private:
  struct Impl;
  std::unique_ptr<Impl> impl;
};
