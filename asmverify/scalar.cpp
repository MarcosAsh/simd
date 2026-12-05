#include "machine.h"
#include <llvm/ADT/StringSwitch.h>
#include <llvm/Support/MathExtras.h>

using llvm::APInt;
using llvm::StringRef;

namespace {

struct Scalar {
  Machine &m;
  const Inst &i;
  DAG &d;

  E reg(unsigned n) const { return m.read(i.reg(n)); }
  void write(unsigned n, E value) { m.write(i.reg(n), value); }
  unsigned width() const { return i.reg(0).starts_with("W") ? 32 : 64; }
  uint64_t imm(unsigned n) const { return i.imm(n); }
  bool overlap(unsigned a, unsigned b) const {
    return i.mri->regsOverlap(i.mc.getOperand(a).getReg(), i.mc.getOperand(b).getReg());
  }

  E shifted(E value, unsigned encoding) {
    unsigned k = encoding & 63;
    if (!k)
      return value;
    switch (encoding >> 6) {
    case 0: return d.shl(value, k);
    case 1: return d.lshr(value, k);
    case 2: return d.ashr(value, k);
    case 3: return d.bor(d.lshr(value, k), d.shl(value, d.width(value) - k));
    default: m.error("invalid shift");
    }
  }

  E extended(E value, unsigned encoding, unsigned bits) {
    unsigned ext = encoding >> 3;
    unsigned n = std::min({8U << (ext & 3), d.width(value), bits});
    value = d.extract(value, 0, n);
    value = (ext & 4) ? d.sext(value, bits) : d.zext(value, bits);
    return d.shl(value, encoding & 7);
  }

  void arithmetic() {
    E a = reg(1), b;
    unsigned bits = d.width(a);
    if (i.op.ends_with("ri"))
      b = d.lit(bits, imm(2) << imm(3));
    else if (i.op.ends_with("rs"))
      b = shifted(reg(2), imm(3));
    else
      b = extended(reg(2), imm(3), bits);
    bool sub = i.op.starts_with("SUB");
    E r = sub ? d.sub(a, b) : d.add(a, b);
    if (i.op.starts_with("SUBS") || i.op.starts_with("ADDS")) {
      m.n = d.extract(r, bits - 1, 1);
      m.z = sub ? d.eq(a, b) : d.eq(r, d.lit(bits, 0));
      m.c = sub ? d.bnot(d.ult(a, b)) : d.ult(r, a);
      E signDiff = d.bxor(a, b);
      E overflow = d.band(sub ? signDiff : d.bnot(signDiff), d.bxor(a, r));
      m.v = d.extract(overflow, bits - 1, 1);
    }
    write(0, r);
  }

  void multiplyAdd() { write(0, d.add(d.mul(reg(1), reg(2)), reg(3))); }

  void moveWide() {
    unsigned n = width();
    bool keep = i.op.starts_with("MOVK");
    unsigned shift = imm(keep ? 3 : 2);
    E value = d.lit(n, imm(keep ? 2 : 1) << shift);
    if (keep) {
      E mask = d.lit(n, ~(uint64_t(0xffff) << shift));
      value = d.bor(d.band(reg(1), mask), value);
    } else if (i.op.starts_with("MOVN"))
      value = d.bnot(value);
    write(0, value);
  }

  void bitfield() {
    unsigned n = width(), r = imm(2), s = imm(3);
    E source = reg(1);
    if (s == n - 1) {
      write(0, i.op.starts_with("SBFM") ? d.ashr(source, r) : d.lshr(source, r));
      return;
    }
    if (r == s + 1) {
      write(0, d.shl(source, n - r));
      return;
    }
    unsigned lo = r <= s ? r : 0;
    E field = d.extract(source, lo, s + 1 - lo);
    E value = i.op.starts_with("SBFM") ? d.sext(field, n) : d.zext(field, n);
    write(0, r <= s ? value : d.shl(value, n - r));
  }

  void eorRegister() { write(0, d.bxor(reg(1), shifted(reg(2), imm(3)))); }
  void andRegister() { write(0, d.band(reg(1), shifted(reg(2), imm(3)))); }

  void orRegister() {
    E b = shifted(reg(2), imm(3));
    write(0, d.bor(reg(1), i.op.starts_with("ORN") ? d.bnot(b) : b));
  }

  void andImmediate() {
    unsigned enc = imm(2);
    unsigned n = (enc >> 12) & 1, r = (enc >> 6) & 63, s = enc & 63;
    unsigned mask = (n << 6) | (~s & 63);
    if (mask < 2)
      m.error("invalid logical immediate");
    unsigned elementBits = llvm::bit_floor(mask);
    if (elementBits > width() || (s & (elementBits - 1)) == elementBits - 1)
      m.error("invalid logical immediate");
    auto element = APInt::getLowBitsSet(elementBits, (s & (elementBits - 1)) + 1);
    auto bits = APInt::getSplat(width(), element.rotr(r % elementBits));
    write(0, d.band(reg(1), d.constant(bits)));
  }

  E condition(unsigned cc) {
    E pred;
    switch (cc >> 1) {
    case 0: pred = m.z; break;
    case 1: pred = m.c; break;
    case 2: pred = m.n; break;
    case 3: pred = m.v; break;
    case 4: pred = d.band(m.c, d.bnot(m.z)); break;
    case 5: pred = d.eq(m.n, m.v); break;
    case 6: pred = d.band(d.bnot(m.z), d.eq(m.n, m.v)); break;
    case 7: return d.lit(1, 1);
    default: m.error("invalid condition");
    }
    return (cc & 1) ? d.bnot(pred) : pred;
  }

  void select() { write(0, d.ite(condition(imm(3)), reg(1), reg(2))); }
  void selectIncrement() {
    E b = reg(2);
    write(0, d.ite(condition(imm(3)), reg(1), d.add(b, d.lit(d.width(b), 1))));
  }
  // A prefetch is a hint with no architectural effect and never faults.
  void prefetch() {}
  void branch() { m.next = m.pc + imm(0) * 4; }
  void condBranch() {
    E pred = m.decide(condition(imm(0)));
    if (!d.isConst(pred))
      m.error("symbolic branch");
    if (d.number(pred))
      m.next = m.pc + imm(1) * 4;
  }
  void call() {
    m.x[30] = d.lit(64, m.pc + 4);
    branch();
  }

  void compareBranch() {
    E zero = m.decide(d.eq(reg(0), d.lit(d.width(reg(0)), 0)));
    if (!d.isConst(zero))
      m.error("symbolic branch");
    if (d.number(zero) == i.op.starts_with("CBZ"))
      m.next = m.pc + imm(1) * 4;
  }

  void andFlags() {
    E r = d.band(reg(1), shifted(reg(2), imm(3)));
    unsigned bits = d.width(r);
    m.n = d.extract(r, bits - 1, 1);
    m.z = d.eq(r, d.lit(bits, 0));
    m.c = m.v = d.lit(1, 0);
    write(0, r);
  }

  void ret() {
    E target = reg(0);
    if (!d.isConst(target))
      m.error("symbolic branch");
    m.next = d.number(target);
  }
  void adrp() { write(0, d.lit(64, (m.pc & ~uint64_t(4095)) + imm(1) * 4096)); }

  // A misaligned SP base faults on hardware.
  uint64_t baseAddress(unsigned n) {
    uint64_t base = m.address(reg(n));
    if (i.reg(n) == "SP" && base % 16)
      m.error("misaligned SP base");
    return base;
  }

  void memory() {
    bool load = i.op.starts_with("LD");
    unsigned bits = llvm::StringSwitch<unsigned>(i.op)
                        .StartsWith("LDRBB", 8).StartsWith("STRBB", 8).StartsWith("LDURBB", 8)
                        .StartsWith("LDRSHW", 16)
                        .StartsWith("LDRHH", 16).StartsWith("LDURHH", 16)
                        .StartsWith("STRHH", 16).StartsWith("LDRQ", 128)
                        .StartsWith("LDRW", 32).StartsWith("LDURW", 32)
                        .StartsWith("STRW", 32).Default(64);
    bool post = i.op.ends_with("post"), wb = post || i.op.ends_with("pre");
    unsigned index = wb ? 1 : 0;
    E base = d.lit(64, baseAddress(index + 1));
    E delta;
    if (i.op.ends_with("roX")) {
      unsigned shift = imm(4) ? llvm::Log2_32(bits / 8) : 0;
      delta = d.shl(reg(2), shift);
    } else {
      unsigned scale = i.op.ends_with("ui") ? bits / 8 : 1;
      delta = d.lit(64, imm(index + 2) * scale);
    }
    if (wb && overlap(0, index))
      m.error("unpredictable writeback overlap");
    E adjusted = d.add(base, delta);
    uint64_t addr = m.address(post ? base : adjusted);
    if (load) {
      E value = m.load(addr, bits);
      write(index, i.op.starts_with("LDRSHW") ? d.sext(value, 32) : value);
    } else
      m.store(addr, d.extract(reg(index), 0, bits));
    if (wb)
      write(0, adjusted);
  }

  void pair() {
    bool load = i.op.starts_with("LDP");
    bool wb = !i.op.ends_with("i");
    unsigned a = wb ? 1 : 0, b = a + 1;
    if ((wb && (overlap(0, a) || overlap(0, b))) || (load && overlap(a, b)))
      m.error("unpredictable pair overlap");
    uint64_t base = baseAddress(b + 1);
    unsigned bits = i.op == "STPQi" ? 128 : i.op.drop_front(3).starts_with("W") ? 32 : 64;
    uint64_t adjusted = base + imm(b + 2) * (bits / 8);
    uint64_t addr = i.op.ends_with("post") ? base : adjusted;
    if (load) {
      write(a, m.load(addr, bits));
      write(b, m.load(addr + bits / 8, bits));
    } else {
      m.store(addr, reg(a));
      m.store(addr + bits / 8, reg(b));
    }
    if (wb)
      write(0, d.lit(64, adjusted));
  }
};

} // namespace

bool scalar(Machine &m, const Inst &i) {
  using Handler = void (Scalar::*)();
  Handler f = llvm::StringSwitch<Handler>(i.op)
      .Cases("ADDWri", "ADDXri", "SUBWri", "SUBXri", &Scalar::arithmetic)
      .Cases("ADDWrs", "ADDXrs", "SUBWrs", "SUBXrs", &Scalar::arithmetic)
      .Cases("ADDWrx", "ADDXrx", "SUBWrx", "SUBXrx", &Scalar::arithmetic)
      .Case("ADDXrx64", &Scalar::arithmetic)
      .Cases("SUBSWri", "SUBSXri", "SUBSWrs", "SUBSXrs", &Scalar::arithmetic)
      .Cases("ADDSWri", "ADDSXri", "ADDSWrs", "ADDSXrs", &Scalar::arithmetic)
      .Cases("MADDWrrr", "MADDXrrr", &Scalar::multiplyAdd)
      .Cases("MOVZWi", "MOVZXi", "MOVNWi", "MOVNXi", "MOVKWi", "MOVKXi", &Scalar::moveWide)
      .Cases("SBFMWri", "SBFMXri", "UBFMWri", "UBFMXri", &Scalar::bitfield)
      .Cases("ORNWrs", "ORNXrs", "ORRWrs", "ORRXrs", &Scalar::orRegister)
      .Case("EORWrs", &Scalar::eorRegister)
      .Case("ANDWrs", &Scalar::andRegister)
      .Cases("ANDWri", "ANDXri", &Scalar::andImmediate)
      .Cases("CSELWr", "CSELXr", &Scalar::select)
      .Case("B", &Scalar::branch).Case("Bcc", &Scalar::condBranch).Case("BL", &Scalar::call)
      .Case("RET", &Scalar::ret).Case("ADRP", &Scalar::adrp)
      .Cases("LDRXroX", "LDRHHroX", "LDRXui", "LDRWui", &Scalar::memory)
      .Cases("LDRDui", "LDRQui", "LDRHHui", "LDURHHi", &Scalar::memory)
      .Cases("LDRHHpost", "STRHHui", &Scalar::memory)
      .Cases("LDRBBui", "LDRBBroX", "LDRSHWui", &Scalar::memory)
      .Cases("LDURBBi", "LDRSHWroX", "LDRWroX", "LDRXpost", &Scalar::memory)
      .Cases("LDURWi", "LDRWpost", "STRWroX", &Scalar::memory)
      .Cases("STRBBui", "STRBBroX", "STRBBpost", "STRXui", &Scalar::memory)
      .Case("STRXpre", &Scalar::memory)
      .Cases("STPXi", "STPXpre", "STPXpost", "STPQi", &Scalar::pair)
      .Cases("LDPXi", "LDPXpre", "LDPXpost", &Scalar::pair)
      .Cases("LDPWi", "LDPWpost", "STPWi", "STPWpost", &Scalar::pair)
      .Cases("CBZW", "CBZX", "CBNZW", "CBNZX", &Scalar::compareBranch)
      .Cases("ANDSWrs", "ANDSXrs", &Scalar::andFlags)
      .Cases("CSINCWr", "CSINCXr", &Scalar::selectIncrement)
      .Cases("PRFMui", "PRFMroX", &Scalar::prefetch)
      .Default(nullptr);
  if (!f)
    return i.op == "HINT" && i.imm(0) == 0;
  Scalar s{m, i, m.d};
  (s.*f)();
  return true;
}
