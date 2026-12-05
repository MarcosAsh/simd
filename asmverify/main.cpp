#include "image.h"
#include "h264.h"
#include "machine.h"
#include "normalize.h"
#include "solver.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {

struct Region {
  uint64_t size;
  unsigned bits;
  int64_t min, max;
  size_t count() const { return size / (bits / 8); }
  uint64_t mask() const { return (uint64_t(1) << bits) - 1; }
  uint64_t bias() const { return uint64_t(max - min) == mask() ? 0 : min; }
};

struct Options {
  std::string file, ref, assembly, run, solver, witness;
  Region dst{0, 16, 0, 1023}, block{0, 16, 0, 0}, src{0, 8, 0, 255};
  std::vector<std::pair<std::string, Region>> args;
  uint64_t off = UINT64_MAX, srcOff = 0;
  int64_t stride = 0;
  unsigned timeout = 300, transform = 0;
  bool all = false, confirm = false, haveStride = false, raw = false;
  size_t count() const { return dst.count() + block.count(); }
  size_t samples() const { return count() + src.count(); }
  size_t inputs() const { return samples() + args.size(); }
  const Region &region(size_t index) const {
    if (index >= samples()) return args.at(index - samples()).second;
    return index < dst.count() ? dst : index < count() ? block : src;
  }
  std::string location(size_t index) const {
    if (index < dst.count())
      return "byte " + std::to_string(index * (dst.bits / 8));
    if (index >= count())
      return "source byte " + std::to_string(index - count());
    return "block byte " + std::to_string((index - dst.count()) * (block.bits / 8));
  }
};

constexpr const char *usage =
    "usage: asmverify ELF (--ref SYM --asm SYM | --run SYM) --region SIZE "
    "--ptr OFF --stride S [--sample-bits N] [--max N] [--block SIZE "
    "[--block-bits N] [--block-min N] [--block-max N] [--h264-transform 4|8]] "
    "[--src SIZE [--src-ptr OFF]] [--arg WN=V|WN=LOW:HIGH]... "
    "[--solver PATH] [--timeout SECONDS] [--all] [--confirm] [--raw] [--witness FILE]";

template<class T> T integer(llvm::StringRef arg) {
  T result;
  if (arg.getAsInteger(0, result))
    throw std::runtime_error("invalid integer: " + arg.str());
  return result;
}

bool validWidth(unsigned bits) { return bits == 8 || bits == 16 || bits == 32; }

Options parse(int argc, char **argv) {
  if (argc < 2)
    throw std::runtime_error(usage);
  Options o;
  o.file = argv[1];
  const char *env = std::getenv("ASMVERIFY_SOLVER");
  o.solver = env && *env ? env :
    "bitwuzla";
  bool haveMin = false, haveMax = false, haveBlockOpts = false;
  for (int i = 2; i < argc; ++i) {
    llvm::StringRef opt(argv[i]);
    if (opt == "--all" || opt == "--confirm" || opt == "--raw") {
      (opt == "--all" ? o.all : opt == "--confirm" ? o.confirm : o.raw) = true;
      continue;
    }
    if (++i >= argc)
      throw std::runtime_error("missing value for " + opt.str());
    llvm::StringRef val(argv[i]);
    if (opt == "--ref") o.ref = val.str();
    else if (opt == "--asm") o.assembly = val.str();
    else if (opt == "--run") o.run = val.str();
    else if (opt == "--region") o.dst.size = integer<uint64_t>(val);
    else if (opt == "--ptr") o.off = integer<uint64_t>(val);
    else if (opt == "--stride") {
      o.stride = integer<int64_t>(val);
      o.haveStride = true;
    } else if (opt == "--max") o.dst.max = integer<uint32_t>(val);
    else if (opt == "--sample-bits") o.dst.bits = integer<unsigned>(val);
    else if (opt == "--block") {
      o.block.size = integer<uint64_t>(val);
      haveBlockOpts = true;
    } else if (opt == "--block-bits") {
      o.block.bits = integer<unsigned>(val);
      haveBlockOpts = true;
    } else if (opt == "--block-min") {
      o.block.min = integer<int64_t>(val);
      haveMin = true;
    } else if (opt == "--block-max") {
      o.block.max = integer<int64_t>(val);
      haveMax = true;
    } else if (opt == "--h264-transform") {
      o.transform = integer<unsigned>(val);
      if (o.transform != 4 && o.transform != 8)
        throw std::runtime_error("expected a 4x4 or 8x8 transform");
    } else if (opt == "--src") o.src.size = integer<uint64_t>(val);
    else if (opt == "--src-ptr") o.srcOff = integer<uint64_t>(val);
    else if (opt == "--arg") {
      auto [reg, range] = val.split('=');
      auto [low, high] = range.split(':');
      Region r{4, 32, integer<int32_t>(low), integer<int32_t>(high.empty() ? low : high)};
      if (r.min > r.max || !reg.starts_with("W"))
        throw std::runtime_error("invalid argument range: " + val.str());
      for (auto &a : o.args)
        if (a.first == reg) throw std::runtime_error("duplicate argument: " + reg.str());
      o.args.emplace_back(reg.str(), r);
    } else if (opt == "--timeout") o.timeout = integer<unsigned>(val);
    else if (opt == "--solver") o.solver = val.str();
    else if (opt == "--witness") o.witness = val.str();
    else throw std::runtime_error("unknown option: " + opt.str());
  }
  if (o.run.empty() ? (o.ref.empty() || o.assembly.empty())
                    : (!o.ref.empty() || !o.assembly.empty()))
    throw std::runtime_error(usage);
  for (auto &r : {o.dst, o.block})
    if (!validWidth(r.bits) || r.size > UINT32_MAX || r.size % (r.bits / 8))
      throw std::runtime_error("invalid region size or element width");
  if (o.off >= o.dst.size || !o.haveStride || !o.timeout ||
      (o.run.empty() && uint64_t(o.dst.max) > o.dst.mask()))
    throw std::runtime_error("invalid pointer offset, stride, timeout or sample maximum");
  int64_t half = int64_t(1) << (o.block.bits - 1);
  if (!haveMin) o.block.min = -half;
  if (!haveMax) o.block.max = half - 1;
  if ((!o.block.size && (haveBlockOpts || haveMin || haveMax)) ||
      o.block.min < -half || o.block.max >= half || o.block.min > o.block.max ||
      o.inputs() > UINT32_MAX)
    throw std::runtime_error("invalid signed block range or size");
  if ((o.src.size && (o.block.size || o.src.size > INT32_MAX)) || (o.srcOff && o.srcOff >= o.src.size))
    throw std::runtime_error("a source region excludes a block and must fit 32 bits");
  if (o.transform && (o.block.bits != 16 || o.block.count() != o.transform * o.transform ||
                      o.dst.bits != 8))
    throw std::runtime_error("H.264 bounds require byte pixels and a signed 16-bit coefficient block");
  return o;
}

void printHex(std::ostream &out, const std::vector<uint64_t> &values, const Options &o) {
  out << std::hex << std::setfill('0');
  for (size_t i = 0; i < values.size(); ++i) {
    if (i) out << ' ';
    out << std::setw(o.region(i).bits / 4) << values[i];
  }
  out << std::dec << std::setfill(' ') << '\n';
  if (!out)
    throw std::runtime_error("error writing hex output");
}

std::vector<E> execute(DAG &d, const Image &elf, const std::vector<E> &inputs,
                       const Options &o, const std::string &sym,
                       std::function<E(E)> simplify = {}) {
  auto at = [&](size_t i) { return inputs.begin() + i; };
  Machine m(d, elf, {at(0), at(o.count())}, o.dst.count(), o.off, o.stride);
  if (o.src.size)
    m.attachSource({at(o.count()), at(o.samples())}, o.srcOff, o.stride);
  for (size_t i = 0; i < o.args.size(); ++i)
    m.argument(o.args[i].first, inputs[o.samples() + i]);
  m.simplify = std::move(simplify);
  m.run(sym);
  std::vector<E> out;
  out.reserve(inputs.size());
  auto collect = [&](const std::vector<E> &buffer, unsigned bytes) {
    for (size_t i = 0; i < buffer.size(); i += bytes) {
      E value = buffer[i];
      for (unsigned j = 1; j < bytes; ++j)
        value = d.concat(buffer[i + j], value);
      out.push_back(value);
    }
  };
  collect(m.buffer, o.dst.bits / 8);
  collect(m.block, o.block.bits / 8);
  return out;
}

std::vector<SignedBound> conditions(DAG &d, const Options &o, const std::vector<E> &inputs) {
  if (!o.transform) return {};
  return h264Bounds(d, {inputs.begin() + o.dst.count(), inputs.begin() + o.count()}, o.transform);
}

std::vector<uint64_t> concrete(const Image &elf, const std::vector<uint64_t> &buf,
                               const Options &o, const std::string &sym) {
  DAG d;
  std::vector<E> inputs;
  inputs.reserve(buf.size());
  for (size_t i = 0; i < buf.size(); ++i)
    inputs.push_back(d.lit(o.region(i).bits, buf[i]));
  for (auto c : conditions(d, o, inputs))
    if (!d.number(c.predicate(d)))
      throw std::runtime_error("input exceeds H.264 transform bounds");
  std::vector<uint64_t> out;
  for (E value : execute(d, elf, inputs, o, sym)) {
    if (!d.isConst(value))
      throw std::runtime_error(sym + ": buffer depends on unspecified entry registers");
    out.push_back(d.number(value));
  }
  return out;
}

void run(const Image &elf, const Options &o) {
  elf.symbol(o.run);
  for (auto &[reg, r] : o.args)
    if (r.min != r.max)
      throw std::runtime_error("--run needs a concrete value for " + reg);
  std::vector<uint64_t> buf;
  std::string word;
  bool seen = false;
  while (std::cin >> word) {
    uint64_t value;
    const Region &r = o.region(buf.size());
    if (llvm::StringRef(word).getAsInteger(16, value) || value > r.mask())
      throw std::runtime_error("invalid hex sample: " + word);
    if (((value - r.bias()) & r.mask()) > uint64_t(r.max - r.min))
      throw std::runtime_error("sample " + word + " outside the proof domain at " +
                               o.location(buf.size()));
    buf.push_back(value);
    if (buf.size() == o.samples()) {
      for (auto &arg : o.args)
        buf.push_back(uint64_t(arg.second.min) & arg.second.mask());
      printHex(std::cout, concrete(elf, buf, o, o.run), o);
      buf.clear();
      seen = true;
    }
  }
  if (!std::cin.eof() || !seen || !buf.empty())
    throw std::runtime_error("incomplete hex buffer");
}
struct Position {
  int64_t row, byte;
};

Position position(const Options &o, uint64_t index) {
  int64_t delta = int64_t(index * (o.dst.bits / 8)) - int64_t(o.off);
  if (!o.stride)
    return {0, delta};
  __int128_t pitch = o.stride < 0 ? -__int128_t(o.stride) : o.stride;
  int64_t row = delta >= 0 ? delta / pitch : -1 - ((-1 - delta) / pitch);
  return {o.stride < 0 ? -row : row, int64_t(delta - row * pitch)};
}


void report(const Image &elf, const Options &o, const std::vector<uint64_t> &buf,
            size_t query, bool first) {
  auto ref = concrete(elf, buf, o, o.ref);
  auto assembly = concrete(elf, buf, o, o.assembly);
  if (ref[query] == assembly[query])
    throw std::runtime_error("solver model did not reproduce at queried sample " +
                             std::to_string(query));
  size_t diff = std::mismatch(ref.begin(), ref.end(), assembly.begin()).first - ref.begin();
  std::vector<uint64_t> samples(buf.begin(), buf.begin() + o.samples());
  if (first && !o.witness.empty()) {
    std::ofstream out(o.witness);
    printHex(out, samples, o);
    out.close();
    if (!out) throw std::runtime_error("could not write " + o.witness);
  }
  std::cout << "MISMATCH at queried " << o.location(query) << "\ninput (hex)\n";
  printHex(std::cout, samples, o);
  for (size_t i = 0; i < o.args.size(); ++i)
    std::cout << (i ? " " : "arguments ") << o.args[i].first << '=' << int32_t(buf[o.samples() + i])
              << (i + 1 == o.args.size() ? "\n" : "");
  std::cout << "first difference at " << o.location(diff);
  if (diff < o.dst.count()) {
    auto p = position(o, diff);
    unsigned bytes = o.dst.bits / 8;
    std::cout << " (row " << p.row;
    if (p.byte % int64_t(bytes))
      std::cout << ", byte " << p.byte;
    else
      std::cout << ", sample " << p.byte / int64_t(bytes);
    std::cout << ')';
  }
  std::cout << ": ref=" << ref[diff] << " asm=" << assembly[diff] << '\n';
}

std::vector<bool> unknowns(const DAG &d) {
  std::vector<bool> result(d.nodes.size());
  for (E id = 0; id < d.nodes.size(); ++id) {
    const auto &n = d.nodes[id];
    bool unknown = n.op == Op::Undef;
    for (unsigned j = 0; j < n.arity(); ++j)
      unknown |= result[n.operand(j)];
    result[id] = unknown;
  }
  return result;
}

int verify(const Image &elf, const Options &o) {
  auto start = std::chrono::steady_clock::now();
  if (elf.symbol(o.ref) == elf.symbol(o.assembly))
    throw std::runtime_error("--ref and --asm resolve to the same address");
  DAG d;
  std::vector<E> inputs;
  size_t count = o.count(), total = o.inputs();
  for (size_t i = 0; i < total; ++i) {
    const Region &r = o.region(i);
    E raw = r.min == r.max ? d.lit(r.bits, 0) : d.var(r.bits, i, r.max - r.min);
    inputs.push_back(d.add(raw, d.lit(r.bits, r.bias())));
  }
  auto bounds = conditions(d, o, inputs);
  Normalizer normal(d);
  std::vector<E> predicates;
  for (auto bound : bounds) {
    predicates.push_back(bound.predicate(d));
    normal.assumeSigned(bound.value, bound.low, bound.high);
  }
  auto decide = [&](E value) { return normal.simplify(value); };
  auto ref = execute(d, elf, inputs, o, o.ref, decide);
  auto assembly = execute(d, elf, inputs, o, o.assembly, decide);
  auto unknown = unknowns(d);
  for (size_t i = 0; i < count; ++i)
    if (unknown[ref[i]] || unknown[assembly[i]])
      throw std::runtime_error("output depends on unspecified entry registers at " + o.location(i));

  unsigned queries = 0, mismatches = 0;
  bool timedOut = false;
  // Contradictory assumptions would make every comparison unsat.
  if (!predicates.empty()) {
    std::vector<uint64_t> model(total);
    std::string why = "unsat";
    try {
      if (solve(d, predicates, o.solver, o.timeout, model, queries) == Verdict::Sat)
        why.clear();
    } catch (const std::runtime_error &err) {
      why = err.what();
    }
    if (!why.empty())
      throw std::runtime_error("empty input domain (" + why + ")");
  }
  for (size_t i = 0; i < count; ++i) {
    if (ref[i] == assembly[i]) continue;
    E a = o.raw ? ref[i] : normal.simplify(ref[i]);
    E b = o.raw ? assembly[i] : normal.simplify(assembly[i]);
    std::vector<uint64_t> model(total);
    Verdict verdict;
    try {
      verdict = solve(d, a, b, predicates, o.solver, o.timeout, model, queries, o.confirm);
    } catch (const SolverTimeout &err) {
      std::cerr << "asmverify: " << err.what() << " at output " << o.location(i) << '\n';
      timedOut = true;
      break;
    } catch (const std::runtime_error &err) {
      throw std::runtime_error(std::string(err.what()) + " at output " + o.location(i));
    }
    if (verdict == Verdict::Sat) {
      for (size_t j = 0; j < total; ++j)
        model[j] = (model[j] + o.region(j).bias()) & o.region(j).mask();
      report(elf, o, model, i, mismatches++ == 0);
      if (!o.all) break;
    }
  }
  double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  std::cout << (mismatches ? "DIFFERENT" : timedOut ? "TIMEOUT" : "EQUIVALENT") << " (" << queries
            << (queries == 1 ? " query, " : " queries, ")
            << std::fixed << std::setprecision(3) << seconds << " s, stride " << o.stride
            << ", ptr " << o.off << ")\n";
  return mismatches ? 1 : timedOut ? 2 : 0;
}

} // namespace

int main(int argc, char **argv) {
  try {
    if (argc == 2 && llvm::StringRef(argv[1]) == "--help") {
      std::cout << usage << "\n\n"
          "Region, pointer offset and stride are in bytes. Samples are little-endian.\n"
          "With --block, x1 points to the signed block and x2 holds stride.\n"
          "Block elements follow destination samples in hex buffers. Block bounds default\n"
          "to the full signed element range (16 bits by default). --h264-transform applies\n"
          "the 8-bit H.264 inverse transform intermediate limits, plus FFmpeg's +32 rounding\n"
          "headroom on the final values, to transposed coefficients.\n"
          "--run rejects samples outside --max, the block range or the transform limits.\n"
          "Each run must restore SP, x19-x29 and d8-d15. --confirm reruns every unsat\n"
          "query with another SAT backend and no rewriting, and fails on disagreement.\n"
          "Defaults are 16-bit samples, maximum 1023 and 300 seconds per query.\n"
          "--run reads complete buffers of whitespace-separated hex samples,\n"
          "and writes one buffer per line. --witness saves the first failing input\n"
          "in the same format. ASMVERIFY_SOLVER overrides the default Bitwuzla path.\n"
          "--src adds a read-only byte region; x1 points --src-ptr bytes into it and x2\n"
          "holds stride. Its bytes follow the destination in hex buffers. --arg sets a\n"
          "32-bit argument register, concrete or bounded symbolic; the upper half of its\n"
          "X register stays unspecified.\n"
          "--raw sends the outputs to the solver without range-based simplification.\n"
          "Exit status is 0 for equivalent, 1 for different, 2 for unknown or error.\n";
      return 0;
    }
    auto o = parse(argc, argv);
    Image elf(o.file);
    if (o.run.empty()) return verify(elf, o);
    run(elf, o);
    return 0;
  } catch (const std::exception &err) {
    std::cerr << "asmverify: " << err.what() << '\n';
    return 2;
  }
}
