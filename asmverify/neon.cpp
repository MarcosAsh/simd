#include "machine.h"

namespace {

struct Neon {
  Machine &m;
  const Inst &i;
  DAG &d;

  E reg(unsigned operand) { return m.read(i.reg(operand)); }
  E lane(unsigned operand, unsigned bits, unsigned index) {
    return d.extract(reg(operand), bits * index, bits);
  }

  template <typename F> E lanes(unsigned count, F element) {
    E value = element(0);
    for (unsigned j = 1; j < count; ++j)
      value = d.concat(element(j), value);
    return value;
  }

  E splat(E value, unsigned count) {
    return lanes(count, [&](unsigned) { return value; });
  }

  E insert(E dest, E src, unsigned index) {
    unsigned bits = d.width(src), low = index * bits, end = low + bits;
    E v = low ? d.concat(src, d.extract(dest, 0, low)) : src;
    if (end < d.width(dest))
      v = d.concat(d.extract(dest, end, d.width(dest) - end), v);
    return v;
  }

  E binary(Op op, unsigned bits, unsigned count) {
    return lanes(count, [&](unsigned j) {
      return d.binary(op, lane(1, bits, j), lane(2, bits, j));
    });
  }

  E addPair(unsigned bits, unsigned count) {
    return lanes(count, [&](unsigned j) {
      unsigned src = j < count / 2 ? 1 : 2, a = (2 * j) % count;
      return d.add(lane(src, bits, a), lane(src, bits, a + 1));
    });
  }

  E addAcross() {
    E sum = lane(1, 16, 0);
    for (unsigned j = 1; j < 8; ++j)
      sum = d.add(sum, lane(1, 16, j));
    return sum;
  }

  E addPairLong() {
    return lanes(4, [&](unsigned j) {
      return d.add(d.sext(lane(1, 16, j * 2), 32),
                   d.sext(lane(1, 16, j * 2 + 1), 32));
    });
  }

  E duplicate(unsigned bits) { return splat(lane(1, bits, i.imm(2)), 128 / bits); }

  E extractBytes() {
    unsigned offset = i.imm(3) * 8;
    if (!offset)
      return reg(1);
    return d.concat(d.extract(reg(2), 0, offset),
                    d.extract(reg(1), offset, 128 - offset));
  }

  E reverse64() {
    return lanes(8, [&](unsigned j) { return lane(1, 16, j ^ 3); });
  }

  E transpose(unsigned bits) {
    unsigned odd = i.op.starts_with("TRN2");
    return lanes(d.width(reg(1)) / bits, [&](unsigned j) {
      return lane(1 + j % 2, bits, (j & ~1U) + odd);
    });
  }

  E roundRight(E a, unsigned shift, unsigned outBits, bool sign = false) {
    uint64_t half = uint64_t(1) << (shift - 1);
    if (outBits + shift <= d.width(a))
      return d.extract(d.add(a, d.lit(d.width(a), half)), shift, outBits);
    unsigned bits = d.width(a) + 1;
    E bias = d.lit(bits, half);
    E sum = d.add(sign ? d.sext(a, bits) : d.zext(a, bits), bias);
    return d.resize(sign ? d.ashr(sum, shift) : d.lshr(sum, shift), outBits);
  }

  E shiftLong(bool sign) {
    return lanes(4, [&](unsigned j) {
      E x = lane(1, 16, j);
      return d.shl(sign ? d.sext(x, 32) : d.zext(x, 32), i.imm(2));
    });
  }

  E subWide(bool wideFirst) {
    return lanes(4, [&](unsigned j) {
      E x = wideFirst ? lane(1, 32, j) : d.sext(lane(1, 16, j), 32);
      return d.sub(x, d.sext(lane(2, 16, j), 32));
    });
  }

  E multiplyAddLong(unsigned first) {
    E b = d.sext(lane(3, 16, i.imm(4)), 32);
    return lanes(4, [&](unsigned j) {
      E a = d.sext(lane(2, 16, first + j), 32);
      return d.add(lane(1, 32, j), d.mul(a, b));
    });
  }

  E saturatingNarrow(unsigned bits, unsigned shift, bool top) {
    unsigned src = top ? 2 : 1;
    E zero = d.lit(2 * bits, 0), max = d.lit(2 * bits, (1U << bits) - 1);
    E result = lanes(64 / bits, [&](unsigned j) {
      E x = d.ashr(lane(src, 2 * bits, j), shift);
      E pos = d.ite(d.slt(x, zero), zero, x);
      return d.resize(d.ite(d.ult(max, pos), max, pos), bits);
    });
    return top ? d.concat(result, d.extract(reg(1), 0, 64)) : result;
  }

  E signedMin() {
    return lanes(8, [&](unsigned j) {
      E a = lane(1, 16, j), b = lane(2, 16, j);
      return d.ite(d.slt(a, b), a, b);
    });
  }

  // A misaligned SP base faults on hardware.
  uint64_t baseAddress(unsigned n) {
    uint64_t base = m.address(reg(n));
    if (i.reg(n) == "SP" && base % 16)
      m.error("misaligned SP base");
    return base;
  }

  void writeback(unsigned rm, unsigned bytes) {
    E amount = i.reg(rm) == "XZR" ? d.lit(64, bytes) : reg(rm);
    m.write(i.reg(0), d.add(reg(rm - 1), amount));
  }

  void transfer(unsigned count, bool load, bool post) {
    unsigned op = post ? 1 : 0;
    llvm::StringRef name = i.reg(op).split('_').first;
    unsigned first;
    unsigned bits = name.consume_front("Q") ? 128 : 64;
    if ((bits == 64 && !name.consume_front("D")) || name.getAsInteger(10, first) || first >= 32)
      m.error("invalid vector list " + i.reg(op).str());
    uint64_t addr = baseAddress(op + 1);
    for (unsigned j = 0; j < count; ++j) {
      E &v = m.vec[(first + j) % 32];
      if (load)
        v = d.zext(m.load(addr + bits / 8 * j, bits), 128);
      else
        m.store(addr + bits / 8 * j, d.extract(v, 0, bits));
    }
    if (post)
      writeback(3, bits / 8 * count);
  }

  void loadLane(unsigned bits) {
    E x = m.load(baseAddress(4), bits);
    m.write(i.reg(1), insert(reg(2), x, i.imm(3)));
    writeback(5, bits / 8);
  }

  void loadReplicate(bool post) {
    m.write(i.reg(post), splat(m.load(baseAddress(post + 1), 16), 8));
    if (post)
      writeback(3, 2);
  }

  void laneTransfer(unsigned bits, bool load, bool post) {
    unsigned v = post, index = v + 1 + load, base = index + 1;
    uint64_t addr = baseAddress(base);
    if (load)
      m.write(i.reg(v), insert(reg(v + 1), m.load(addr, bits), i.imm(index)));
    else
      m.store(addr, lane(v, bits, i.imm(index)));
    if (post)
      writeback(base + 1, bits / 8);
  }

  bool byteLanes() {
    auto op = i.op;
    E result;
    if (op == "LD1i16" || op == "LD1i32" || op == "ST1i16_POST") {
      laneTransfer(op.contains("i16") ? 16 : 32, op.starts_with("LD"), op.ends_with("_POST"));
      return true;
    }
    if (op == "LD1Twov8b_POST") {
      transfer(2, true, true);
      return true;
    }
    if (op == "DUPv8i8gpr")
      result = splat(d.extract(reg(1), 0, 8), 8);
    else if (op == "EXTv8i8") {
      unsigned offset = i.imm(3) * 8;
      result = offset ? d.concat(d.extract(reg(2), 0, offset), d.extract(reg(1), offset, 64 - offset))
                      : reg(1);
    } else if (op == "UMULLv8i8_v8i16" || op == "UMLALv8i8_v8i16") {
      unsigned acc = op.starts_with("UMLAL");
      result = lanes(8, [&](unsigned j) {
        E p = d.mul(d.zext(lane(1 + acc, 8, j), 16), d.zext(lane(2 + acc, 8, j), 16));
        return acc ? d.add(lane(1, 16, j), p) : p;
      });
    } else if (op == "RSHRNv8i8_shift")
      result = lanes(8, [&](unsigned j) { return roundRight(lane(1, 16, j), i.imm(2), 8); });
    else if (op == "URHADDv8i8")
      result = lanes(8, [&](unsigned j) {
        E sum = d.add(d.zext(lane(1, 8, j), 9), d.zext(lane(2, 8, j), 9));
        return d.extract(d.add(sum, d.lit(9, 1)), 1, 8);
      });
    else if (op == "REV64v2i32" || op == "REV64v4i32")
      result = lanes(d.width(reg(1)) / 32, [&](unsigned j) { return lane(1, 32, j ^ 1); });
    else
      return false;
    m.write(i.reg(0), result);
    return true;
  }

  bool execute() {
    auto op = i.op;
    E result;
    if (op == "LD1i16_POST" || op == "LD1i32_POST")
      loadLane(op == "LD1i16_POST" ? 16 : 32);
    else if (op == "ST1i32_POST") {
      m.store(baseAddress(3), lane(1, 32, i.imm(2)));
      writeback(4, 4);
    } else if (op == "LD1Rv8h" || op == "LD1Rv8h_POST")
      loadReplicate(op.ends_with("_POST"));
    else if (op == "LD1Fourv4h")
      transfer(4, true, false);
    else if (op == "LD1Onev8h" || op == "LD1Onev8h_POST" ||
             op == "LD1Twov8h" || op == "LD1Twov8h_POST" ||
             op == "LD1Onev8b_POST" || op == "ST1Onev8b_POST" ||
             op == "ST1Onev8h_POST" || op == "ST1Twov8h_POST" ||
             op == "LD1Onev8b" || op == "LD1Onev8h")
      transfer(op.contains("Two") ? 2 : 1, op.starts_with("LD"), op.ends_with("_POST"));
    else {
      if (op == "ADDv8i16")
        result = binary(Op::Add, 16, 8);
      else if (op == "ADDv4i16")
        result = binary(Op::Add, 16, 4);
      else if (op == "ADDv4i32")
        result = binary(Op::Add, 32, 4);
      else if (op == "SUBv8i16")
        result = binary(Op::Sub, 16, 8);
      else if (op == "SUBv4i16")
        result = binary(Op::Sub, 16, 4);
      else if (op == "SUBv4i32")
        result = binary(Op::Sub, 32, 4);
      else if (op == "MULv8i16")
        result = binary(Op::Mul, 16, 8);
      else if (op == "ADDPv8i16")
        result = addPair(16, 8);
      else if (op == "ADDPv4i32")
        result = addPair(32, 4);
      else if (op == "ADDVv8i16v")
        result = addAcross();
      else if (op == "SADDLPv8i16_v4i32")
        result = addPairLong();
      else if (op == "DUPv4i32lane" || op == "DUPv8i16lane")
        result = duplicate(op == "DUPv4i32lane" ? 32 : 16);
      else if (op == "ORRv16i8")
        result = d.bor(reg(1), reg(2));
      else if (op == "REV64v8i16")
        result = reverse64();
      else if (op == "EXTv16i8")
        result = extractBytes();
      else if (op == "TRN1v4i16" || op == "TRN2v4i16" || op == "TRN1v8i16" || op == "TRN2v8i16")
        result = transpose(16);
      else if (op == "TRN1v2i32" || op == "TRN2v2i32" || op == "TRN1v4i32" || op == "TRN2v4i32")
        result = transpose(32);
      else if (op == "TRN1v2i64" || op == "TRN2v2i64")
        result = transpose(64);
      else if (op == "INSvi32gpr")
        result = insert(reg(1), d.resize(reg(3), 32), i.imm(2));
      else if (op == "INSvi16gpr")
        result = insert(reg(1), d.resize(reg(3), 16), i.imm(2));
      else if (op == "INSvi64lane")
        result = insert(reg(1), lane(3, 64, i.imm(4)), i.imm(2));
      else if (op == "SSHRv4i16_shift" || op == "SSHRv8i16_shift")
        result = lanes(d.width(reg(1)) / 16, [&](unsigned j) {
          return d.ashr(lane(1, 16, j), i.imm(2));
        });
      else if (op == "SRSHRv8i16_shift")
        result = lanes(8, [&](unsigned j) { return roundRight(lane(1, 16, j), i.imm(2), 16, true); });
      else if (op == "UADDWv8i8_v8i16")
        result = lanes(8, [&](unsigned j) { return d.add(lane(1, 16, j), d.zext(lane(2, 8, j), 16)); });
      else if (op == "SHLv4i32_shift" || op == "SHLv4i16_shift") {
        unsigned bits = op == "SHLv4i32_shift" ? 32 : 16;
        result = lanes(4, [&](unsigned j) { return d.shl(lane(1, bits, j), i.imm(2)); });
      }
      else if (op == "RSHRNv4i16_shift" || op == "URSHRv4i16_shift") {
        unsigned bits = op == "RSHRNv4i16_shift" ? 32 : 16;
        result = lanes(4, [&](unsigned j) { return roundRight(lane(1, bits, j), i.imm(2), 16); });
      } else if (op == "SSHLLv4i16_shift" || op == "USHLLv4i16_shift")
        result = shiftLong(op.starts_with("S"));
      else if (op == "SSUBWv4i16_v4i32" || op == "SSUBLv4i16_v4i32")
        result = subWide(op.starts_with("SSUBW"));
      else if (op == "SMLALv4i16_indexed" || op == "SMLALv8i16_indexed")
        result = multiplyAddLong(op == "SMLALv8i16_indexed" ? 4 : 0);
      else if (op == "MVNIv8i16" || op == "MOVIv8i16" || op == "MOVIv4i32") {
        unsigned bits = op == "MOVIv4i32" ? 32 : 16;
        uint64_t imm = uint64_t(i.imm(1)) << i.imm(2);
        result = splat(d.lit(bits, op == "MVNIv8i16" ? ~imm : imm), 128 / bits);
      } else if (op == "SQSHRUNv4i16_shift" || op == "SQSHRUNv8i16_shift") {
        bool top = op == "SQSHRUNv8i16_shift";
        result = saturatingNarrow(16, i.imm(top ? 3 : 2), top);
      } else if (op == "SQXTUNv8i8")
        result = saturatingNarrow(8, 0, false);
      else if (op == "SMINv8i16")
        result = signedMin();
      else
        return false;
      m.write(i.reg(0), result);
    }
    return true;
  }

  E widen(unsigned operand, unsigned bits, unsigned index, bool sign) {
    E x = lane(operand, bits, index);
    return sign ? d.sext(x, 2 * bits) : d.zext(x, 2 * bits);
  }

  bool filter() {
    auto op = i.op;
    E result;
    if (op == "UADDLv8i8_v8i16" || op == "SADDLv4i16_v4i32" || op == "SADDLv8i16_v4i32") {
      bool sign = op.starts_with("S");
      unsigned bits = sign ? 16 : 8, high = op == "SADDLv8i16_v4i32" ? 4 : 0;
      result = lanes(64 / bits, [&](unsigned j) {
        return d.add(widen(1, bits, high + j, sign), widen(2, bits, high + j, sign));
      });
    } else if (op == "MLAv8i16_indexed" || op == "MLSv8i16_indexed") {
      E k = lane(3, 16, i.imm(4));
      result = lanes(8, [&](unsigned j) {
        E p = d.mul(lane(2, 16, j), k);
        return op.starts_with("MLA") ? d.add(lane(1, 16, j), p) : d.sub(lane(1, 16, j), p);
      });
    } else if (op == "SQRSHRUNv8i8_shift")
      result = lanes(8, [&](unsigned j) {
        E x = roundRight(lane(1, 16, j), i.imm(2), 16, true);
        E zero = d.lit(16, 0), max = d.lit(16, 255);
        return d.resize(d.ite(d.slt(x, zero), zero, d.ite(d.slt(max, x), max, x)), 8);
      });
    else if (op == "URHADDv16i8")
      result = lanes(16, [&](unsigned j) {
        E sum = d.add(widen(1, 8, j, false), widen(2, 8, j, false));
        return d.extract(d.add(sum, d.lit(16, 1)), 1, 8);
      });
    else if (op == "RSHRNv8i16_shift") {
      E low = d.extract(reg(1), 0, 64);
      E high = lanes(4, [&](unsigned j) { return roundRight(lane(2, 32, j), i.imm(3), 16); });
      result = d.concat(high, low);
    } else
      return false;
    m.write(i.reg(0), result);
    return true;
  }
};

} // namespace

bool neon(Machine &m, const Inst &i) {
  Neon n{m, i, m.d};
  return n.byteLanes() || n.execute() || n.filter();
}
