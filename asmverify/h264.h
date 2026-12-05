#pragma once

#include "expr.h"
#include <vector>

struct SignedBound {
  E value;
  int low, high;
  E predicate(DAG &d) const;
};

std::vector<SignedBound> h264Bounds(DAG &d, const std::vector<E> &coeff, unsigned width);
