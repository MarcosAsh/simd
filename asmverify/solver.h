#pragma once

#include "expr.h"
#include <stdexcept>
#include <vector>

enum class Verdict { Sat, Unsat };

struct SolverTimeout : std::runtime_error {
  SolverTimeout() : std::runtime_error("solver timeout") {}
};

Verdict solve(const DAG &, E, E, const std::vector<E> &conditions, const std::string &solver,
              unsigned timeout, std::vector<uint64_t> &model, unsigned &queries,
              bool confirm = false);
// Whether the conditions and input ranges admit any input at all.
Verdict solve(const DAG &, const std::vector<E> &conditions, const std::string &solver,
              unsigned timeout, std::vector<uint64_t> &model, unsigned &queries);
