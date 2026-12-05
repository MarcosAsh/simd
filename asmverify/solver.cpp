#include "solver.h"
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/StringRef.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <climits>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <optional>
#include <poll.h>
#include <set>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

using llvm::StringRef;
using std::runtime_error;
using std::string;
using std::to_string;

namespace {

using Clock = std::chrono::steady_clock;

[[noreturn]] void sysError(const char *what) {
  throw runtime_error(string(what) + ": " + strerror(errno));
}

struct Pipe {
  int fd[2];
  Pipe() {
    if (pipe2(fd, O_CLOEXEC))
      sysError("pipe solver");
  }
  void shut(int i) {
    if (fd[i] != -1)
      close(fd[i]);
    fd[i] = -1;
  }
  ~Pipe() { shut(0); shut(1); }
};

class Solver {
  Pipe in, out;
  pid_t pid;
  struct sigaction oldPipe{};
  Clock::time_point deadline;
  string pending;

  int remaining() const {
    if (deadline == Clock::time_point::max())
      return -1;
    auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now());
    if (left.count() <= 0)
      throw SolverTimeout();
    return std::min<int64_t>(INT_MAX, left.count());
  }

  void ready(short event) const {
    pollfd p{event == POLLIN ? out.fd[0] : in.fd[1], event, 0};
    while (true) {
      int rc = poll(&p, 1, remaining());
      if (rc > 0)
        return;
      if (rc < 0 && errno != EINTR)
        sysError("poll solver");
    }
  }

  bool receive() {
    char buf[8192];
    while (true) {
      ready(POLLIN);
      auto n = read(out.fd[0], buf, sizeof(buf));
      if (n < 0 && (errno == EAGAIN || errno == EINTR))
        continue;
      if (n < 0)
        sysError("read solver");
      pending.append(buf, n);
      return n != 0;
    }
  }

public:
  Solver(const string &path, unsigned timeout, const std::vector<string> &args) {
    deadline = timeout ? Clock::now() + std::chrono::seconds(timeout) : Clock::time_point::max();
    std::vector<char *> argv{const_cast<char *>(path.c_str())};
    for (const auto &a : args)
      argv.push_back(const_cast<char *>(a.c_str()));
    argv.push_back(nullptr);
    pid = fork();
    if (pid == -1)
      sysError("fork solver");
    if (pid == 0) {
      if (setpgid(0, 0) || dup2(in.fd[0], STDIN_FILENO) < 0 || dup2(out.fd[1], STDOUT_FILENO) < 0)
        _exit(126);
      execvp(path.c_str(), argv.data());
      perror(path.c_str());
      _exit(127);
    }
    in.shut(0);
    out.shut(1);
    setpgid(pid, pid);
    struct sigaction ignore{};
    ignore.sa_handler = SIG_IGN;
    sigaction(SIGPIPE, &ignore, &oldPipe);
  }

  ~Solver() {
    sigaction(SIGPIPE, &oldPipe, nullptr);
    if (pid > 0) {
      kill(-pid, SIGKILL);
      kill(pid, SIGKILL);
      while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
    }
  }

  void sendText(StringRef s) {
    while (!s.empty()) {
      ready(POLLOUT);
      auto n = write(in.fd[1], s.data(), std::min<size_t>(s.size(), PIPE_BUF));
      if (n < 0 && (errno == EINTR || errno == EAGAIN))
        continue;
      if (n <= 0)
        sysError("write solver");
      s = s.drop_front(n);
    }
  }

  string line() {
    size_t nl;
    while ((nl = pending.find('\n')) == string::npos)
      if (!receive())
        throw runtime_error("solver closed before verdict: " + pending);
    string result = StringRef(pending).take_front(nl).trim().str();
    pending.erase(0, nl + 1);
    return result;
  }

  string finish(Verdict verdict) {
    sendText("(exit)\n");
    in.shut(1);
    while (receive()) {}
    int status = 0;
    while (true) {
      int left = remaining();
      int rc = waitpid(pid, &status, left < 0 ? 0 : WNOHANG);
      if (rc == pid)
        break;
      if (rc < 0 && errno != EINTR)
        sysError("wait solver");
      if (rc == 0)
        poll(nullptr, 0, std::min(left, 1));
    }
    pid = -1;
    int normal = verdict == Verdict::Sat ? 10 : 20;
    if (!WIFEXITED(status) || (WEXITSTATUS(status) != 0 && WEXITSTATUS(status) != normal))
      throw runtime_error("solver failed after verdict");
    return std::move(pending);
  }
};

string sort(unsigned bits) { return "(_ BitVec " + to_string(bits) + ")"; }
string name(E id) { return "n" + to_string(id); }

string render(const DAG &d, const Node &n) {
  if (n.op == Op::Const) {
    llvm::SmallString<48> digits;
    n.value.toStringUnsigned(digits);
    return "(_ bv" + digits.str().str() + " " + to_string(n.bits) + ")";
  }
  string a = name(n.a), b = name(n.b);
  const char *op;
  switch (n.op) {
  case Op::Extract:
    return "((_ extract " + to_string(n.arg + n.bits - 1) + " " + to_string(n.arg) + ") " + a + ")";
  case Op::Sext: case Op::Zext:
    return string("((_ ") + (n.op == Op::Sext ? "sign" : "zero") + "_extend " +
           to_string(n.bits - d.width(n.a)) + ") " + a + ")";
  case Op::Ite: return "(ite (= " + a + " #b1) " + b + " " + name(n.c) + ")";
  case Op::Eq: case Op::Ult: case Op::Slt:
    op = n.op == Op::Eq ? "=" : n.op == Op::Ult ? "bvult" : "bvslt";
    return string("(ite (") + op + " " + a + " " + b + ") #b1 #b0)";
  case Op::Concat: op = "concat"; break;
  case Op::Add: op = "bvadd"; break;
  case Op::Sub: op = "bvsub"; break;
  case Op::Mul: op = "bvmul"; break;
  case Op::And: op = "bvand"; break;
  case Op::Or: op = "bvor"; break;
  case Op::Xor: op = "bvxor"; break;
  case Op::Shl: op = "bvshl"; break;
  case Op::Lshr: op = "bvlshr"; break;
  case Op::Ashr: op = "bvashr"; break;
  default: throw runtime_error("invalid expression in solver query");
  }
  return string("(") + op + " " + a + " " + b + ")";
}

struct Query {
  string text = "(set-logic QF_BV)\n(set-option :produce-models true)\n";
  std::map<string, E> inputs;


  Query(const DAG &d, E a, E b, const std::vector<E> &conditions, std::optional<E> cut,
        bool compare = true) {
    std::vector<bool> used(d.nodes.size());
    used[a] = used[b] = compare;
    for (E id : conditions)
      used[id] = true;
    for (size_t i = used.size(); i-- > 0;) {
      if (!used[i] || i == cut)
        continue;
      const Node &n = d.nodes[i];
      for (unsigned j = 0; j < n.arity(); ++j)
        used[n.operand(j)] = true;
    }
    for (E id = 0; id < used.size(); ++id) {
      if (!used[id])
        continue;
      const Node &n = d.nodes[id];
      if (n.op == Op::Undef)
        throw runtime_error("output depends on an uninitialized register");
      string symbol = name(id);
      if (id == cut || n.op == Op::Var) {
        text += "(declare-fun " + symbol + " () " + sort(n.bits) + ")\n";
        if (id == cut) continue;
        inputs.emplace(symbol, id);
        if (!n.value.isAllOnes())
          text += "(assert (bvule " + symbol + " (_ bv" + to_string(n.value.getZExtValue()) + " " + to_string(n.bits) + ")))\n";
      } else {
        text += "(define-fun " + symbol + " () " + sort(n.bits) + " " + render(d, n) + ")\n";
      }
    }
    for (E id : conditions)
      text += "(assert (= " + name(id) + " #b1))\n";
    if (compare)
      text += "(assert (distinct " + name(a) + " " + name(b) + "))\n";
    text += "(check-sat)\n";
  }

  string values() const {
    string s = "(get-value (";
    for (const auto &in : inputs)
      s += " " + in.first;
    return s + "))\n";
  }
};

// A shared subexpression can stand for any value in an UNSAT proof.
std::optional<E> commonInput(const DAG &d, E a, E b) {
  if (a == b) return {};
  std::set<E> live{a, b};
  while (live.size() > 1) {
    E id = *live.rbegin();
    const Node &n = d.nodes[id];
    if (n.op == Op::Var) return {};
    live.erase(id);
    for (unsigned i = 0; i < n.arity(); ++i)
      if (!d.isConst(n.operand(i)))
        live.insert(n.operand(i));
  }
  if (live.empty() || !d.nodes[*live.begin()].arity()) return {};
  return *live.begin();
}

class Tokens {
  StringRef s;
public:
  explicit Tokens(StringRef s) : s(s) {}
  StringRef take() {
    s = s.ltrim();
    if (s.empty())
      return {};
    size_t n = (s.front() == '(' || s.front() == ')') ? 1 : s.find_first_of("() \t\n\r");
    StringRef token = s.take_front(n);
    s = s.drop_front(token.size());
    return token;
  }
  void expect(StringRef token) {
    if (take() != token)
      throw runtime_error("malformed solver model");
  }
  uint64_t bitValue(unsigned width) {
    StringRef value = take();
    uint64_t result;
    if (value == "(") {
      expect("_");
      value = take();
      if (!value.consume_front("bv") || value.getAsInteger(10, result))
        throw runtime_error("invalid decimal model value");
      expect(to_string(width));
      expect(")");
    } else {
      unsigned radix = value.consume_front("#b") ? 2 : value.consume_front("#x") ? 16 : 0;
      if (!radix || value.size() * (radix == 2 ? 1 : 4) != width ||
          value.getAsInteger(radix, result))
        throw runtime_error("invalid model bit-vector");
    }
    if (width < 64 && result >= (uint64_t(1) << width))
      throw runtime_error("model value exceeds bit width");
    return result;
  }
};

} // namespace

static Verdict check(Query &q, const DAG &d, const string &path, unsigned timeout,
                     std::vector<uint64_t> &model, const std::vector<string> &args = {}) {
  Solver solver(path, timeout, args);
  solver.sendText(q.text);
  string answer = solver.line();
  if (answer != "unsat" && answer != "sat")
    throw runtime_error("solver returned " + answer);
  Verdict verdict = answer == "sat" ? Verdict::Sat : Verdict::Unsat;
  bool get = verdict == Verdict::Sat && !q.inputs.empty();
  if (get)
    solver.sendText(q.values());
  string output = solver.finish(verdict);
  Tokens tokens(output);
  if (get) {
    tokens.expect("(");
    while (!q.inputs.empty()) {
      tokens.expect("(");
      auto it = q.inputs.find(tokens.take().str());
      if (it == q.inputs.end())
        throw runtime_error("unexpected variable in model");
      const Node &v = d.nodes[it->second];
      uint64_t value = tokens.bitValue(v.bits);
      if (v.arg >= model.size() || v.value.ult(value))
        throw runtime_error("model outside input region or sample range");
      model[v.arg] = value;
      q.inputs.erase(it);
      tokens.expect(")");
    }
    tokens.expect(")");
  }
  tokens.expect("");
  return verdict;
}

// The caller replays a sat model concretely, so only unsat needs a second opinion.
static Verdict confirmed(Query &q, const DAG &d, const string &path, unsigned timeout,
                         std::vector<uint64_t> &model, bool confirm) {
  static const std::vector<string> other{"--sat-solver", "kissat", "--rewrite-level", "0",
                                         "--no-abstraction"};
  Verdict verdict = check(q, d, path, timeout, model);
  if (verdict == Verdict::Unsat && confirm && check(q, d, path, timeout, model, other) != verdict)
    throw runtime_error("solver disagreement: unsat, then sat with kissat and no rewriting");
  return verdict;
}

Verdict solve(const DAG &d, E a, E b, const std::vector<E> &conditions, const string &path,
              unsigned timeout, std::vector<uint64_t> &model, unsigned &queries, bool confirm) {
  if (auto cut = commonInput(d, a, b)) {
    ++queries;
    Query q(d, a, b, {}, cut);
    if (confirmed(q, d, path, timeout, model, confirm) == Verdict::Unsat)
      return Verdict::Unsat;
  }
  ++queries;
  Query q(d, a, b, conditions, {});
  return confirmed(q, d, path, timeout, model, confirm);
}

Verdict solve(const DAG &d, const std::vector<E> &conditions, const string &path,
              unsigned timeout, std::vector<uint64_t> &model, unsigned &queries) {
  ++queries;
  Query q(d, 0, 0, conditions, {}, false);
  return check(q, d, path, timeout, model);
}
