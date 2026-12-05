#include "machine.h"
#include "image.h"
#include <llvm/BinaryFormat/ELF.h>
#include <llvm/MC/MCAsmInfo.h>
#include <llvm/MC/MCContext.h>
#include <llvm/MC/MCDisassembler/MCDisassembler.h>
#include <llvm/MC/MCInstrInfo.h>
#include <llvm/MC/MCInstPrinter.h>
#include <llvm/MC/MCSubtargetInfo.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Object/ELFObjectFile.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/FormatVariadic.h>
#include <algorithm>
#include <stdexcept>

using namespace llvm;
using namespace llvm::object;

static constexpr uint64_t BufferBase = 0x100000000, BlockBase = 0x200000000, SourceBase = 0x300000000;
static constexpr uint64_t StackTop = 0x400000000;
static constexpr uint64_t StackSize = 1 << 20, ReturnPC = UINT64_MAX - 3;

static std::string hexAddress(uint64_t addr) {
  return formatv("{0:x}", addr).str();
}

template<class T> static T checked(Expected<T> value) {
  if (!value)
    throw std::runtime_error(toString(value.takeError()));
  return std::move(*value);
}

struct Section {
  uint64_t base, size, flags;
  StringRef data;
  bool contains(uint64_t addr) const { return addr >= base && addr - base < size; }
};

struct Image::Impl {
  OwningBinary<ObjectFile> file;
  std::unique_ptr<MCRegisterInfo> mri;
  std::unique_ptr<MCInstrInfo> mii;
  std::unique_ptr<MCAsmInfo> mai;
  std::unique_ptr<MCSubtargetInfo> sti;
  std::unique_ptr<MCContext> ctx;
  std::unique_ptr<MCDisassembler> dis;
  std::unique_ptr<MCInstPrinter> printer;
  std::vector<Section> sections;
  std::unordered_map<std::string, uint64_t> symbols;
  std::unordered_map<uint64_t, Inst> code;
};

Image::Image(const std::string &path) : p(std::make_unique<Impl>()) {
  p->file = checked(ObjectFile::createObjectFile(path));
  auto *obj = dyn_cast<ELFObjectFileBase>(p->file.getBinary());
  if (!obj || obj->getArch() != Triple::aarch64 || !obj->isLittleEndian() ||
      obj->getBytesInAddress() != 8 || obj->getEType() != ELF::ET_EXEC)
    throw std::runtime_error("expected a linked little-endian AArch64 executable");

  const auto &elf = cast<ELF64LEObjectFile>(obj)->getELFFile();
  for (const auto &ph : checked(elf.program_headers())) {
    if (ph.p_type != ELF::PT_DYNAMIC)
      continue;
    for (const auto &entry : checked(elf.dynamicEntries())) {
      if (entry.getTag() == ELF::DT_TEXTREL ||
          (entry.getTag() == ELF::DT_FLAGS && (entry.getVal() & ELF::DF_TEXTREL)))
        throw std::runtime_error("ELF has runtime relocations in read-only memory");
    }
    break;
  }
  for (ELFSectionRef sec : obj->sections()) {
    uint64_t flags = sec.getFlags(), base = sec.getAddress(), size = sec.getSize();
    if (!(flags & ELF::SHF_ALLOC) || !size)
      continue;
    if (size > UINT64_MAX - base)
      throw std::runtime_error("invalid section extent");
    reserve(base, size);
    StringRef data;
    if (sec.getType() != ELF::SHT_NOBITS) {
      data = checked(sec.getContents());
      if (data.size() != size)
        throw std::runtime_error("invalid section size");
    }
    p->sections.push_back({base, size, flags, data});
  }
  reserve(StackTop - StackSize, StackSize);
  reserve(ReturnPC, 1);
  for (const auto &sym : obj->symbols()) {
    auto type = checked(sym.getType());
    if (type != SymbolRef::ST_Function && type != SymbolRef::ST_Unknown)
      continue;
    auto section = checked(sym.getSection());
    if (section == obj->section_end() || !section->isText())
      continue;
    uint64_t addr = checked(sym.getAddress());
    auto [it, added] = p->symbols.emplace(checked(sym.getName()).str(), addr);
    if (!added && it->second != addr)
      it->second = ReturnPC;
  }

  LLVMInitializeAArch64TargetInfo();
  LLVMInitializeAArch64TargetMC();
  LLVMInitializeAArch64Disassembler();
  Triple triple("aarch64-linux-gnu");
  std::string err;
  const auto *target = TargetRegistry::lookupTarget(triple, err);
  if (!target)
    throw std::runtime_error(err);
  p->mri.reset(target->createMCRegInfo(triple.str()));
  p->mii.reset(target->createMCInstrInfo());
  p->mai.reset(target->createMCAsmInfo(*p->mri, triple.str(), MCTargetOptions()));
  p->sti.reset(target->createMCSubtargetInfo(triple.str(), "generic", "+neon"));
  p->ctx = std::make_unique<MCContext>(triple, p->mai.get(), p->mri.get(), p->sti.get());
  p->dis.reset(target->createMCDisassembler(*p->sti, *p->ctx));
  p->printer.reset(target->createMCInstPrinter(triple, 0, *p->mai, *p->mii, *p->mri));
}

Image::~Image() = default;

std::string Image::assembly(const Inst &i, uint64_t pc) const {
  std::string s;
  raw_string_ostream os(s);
  p->printer->printInst(&i.mc, pc, "", *p->sti, os);
  return StringRef(s).trim().str();
}

uint64_t Image::symbol(const std::string &name) const {
  auto it = p->symbols.find(name);
  if (it == p->symbols.end() || it->second == ReturnPC)
    throw std::runtime_error("unknown or ambiguous function: " + name);
  return it->second;
}

void Image::reserve(uint64_t base, uint64_t size) const {
  for (const auto &s : p->sections)
    if (base < s.base + s.size && s.base < base + size)
      throw std::runtime_error("overlapping address mappings at " +
                               hexAddress(std::max(base, s.base)));
}

int Image::byte(uint64_t addr) const {
  for (const auto &s : p->sections)
    if (s.contains(addr) && !(s.flags & ELF::SHF_WRITE))
      return s.data.empty() ? 0 : uint8_t(s.data[addr - s.base]);
  return -1;
}

const Inst &Image::decode(uint64_t pc) const {
  if (auto it = p->code.find(pc); it != p->code.end())
    return it->second;
  for (const auto &s : p->sections) {
    if (!(s.flags & ELF::SHF_EXECINSTR) || (s.flags & ELF::SHF_WRITE) ||
        s.data.empty() || !s.contains(pc) || pc % 4 || s.size - (pc - s.base) < 4)
      continue;
    Inst i;
    uint64_t len;
    auto bytes = arrayRefFromStringRef(s.data.substr(pc - s.base, 4));
    if (p->dis->getInstruction(i.mc, len, bytes, pc, nulls()) != MCDisassembler::Success ||
        len != 4)
      break;
    i.op = p->mii->getName(i.mc.getOpcode());
    i.mri = p->mri.get();
    return p->code.emplace(pc, std::move(i)).first->second;
  }
  throw std::runtime_error("cannot decode instruction at PC " + hexAddress(pc));
}

Machine::Machine(DAG &dag, const Image &elf, const std::vector<E> &samples,
                 size_t dstCount, uint64_t off, int64_t stride) : d(dag), image(elf), pc(0), next(0) {
  for (size_t j = 0; j < samples.size(); ++j) {
    auto &region = j < dstCount ? buffer : block;
    for (unsigned i = 0; i < d.width(samples[j]); i += 8)
      region.push_back(d.extract(samples[j], i, 8));
  }
  image.reserve(BufferBase, buffer.size());
  if (!block.empty())
    image.reserve(BlockBase, block.size());
  for (unsigned i = 0; i < x.size(); ++i)
    x[i] = d.undef(64, i);
  x[0] = d.lit(64, BufferBase + off);
  if (!block.empty())
    x[1] = d.lit(64, BlockBase);
  x[block.empty() ? 1 : 2] = d.lit(64, stride);
  x[30] = d.lit(64, ReturnPC);
  sp = d.lit(64, StackTop);
  for (unsigned i = 0; i < vec.size(); ++i)
    vec[i] = d.undef(128, 32 + i);
  n = d.undef(1, 64);
  z = d.undef(1, 65);
  c = d.undef(1, 66);
  v = d.undef(1, 67);
}

static unsigned regBits(StringRef r) {
  switch (r.front()) {
  case 'Q': return 128;
  case 'D': case 'X': return 64;
  case 'S': return r == "SP" ? 64 : 32;
  case 'W': return 32;
  case 'H': return 16;
  case 'B': return 8;
  default: throw std::runtime_error("unsupported register " + r.str());
  }
}

static E &regSlot(Machine &m, StringRef r) {
  if (r == "SP" || r == "WSP") return m.sp;
  unsigned num;
  if (r.drop_front().getAsInteger(10, num))
    m.error("unsupported register " + r.str());
  if (r.front() == 'X' || r.front() == 'W') return m.x.at(num);
  return m.vec.at(num);
}

static StringRef canonicalReg(StringRef r) {
  if (r == "LR") return "X30";
  if (r == "FP") return "X29";
  return r;
}

E Machine::read(StringRef reg) {
  auto r = canonicalReg(reg);
  if (r == "WZR" || r == "XZR") return d.lit(regBits(r), 0);
  return d.extract(regSlot(*this, r), 0, regBits(r));
}

void Machine::write(StringRef reg, E value) {
  auto r = canonicalReg(reg);
  if (r == "WZR" || r == "XZR") return;
  E &slot = regSlot(*this, r);
  slot = d.zext(d.resize(value, regBits(r)), d.width(slot));
}

void Machine::error(const std::string &message) const {
  throw std::runtime_error(message + " at PC " + hexAddress(pc));
}

uint64_t Machine::address(E value) const {
  value = decide(value);
  if (!d.isConst(value)) error("symbolic address");
  return d.number(value);
}

E Machine::decide(E value) const {
  return d.isConst(value) || !simplify ? value : simplify(value);
}

void Machine::attachSource(const std::vector<E> &bytes, uint64_t off, int64_t stride) {
  source = bytes;
  image.reserve(SourceBase, source.size());
  x[1] = d.lit(64, SourceBase + off);
  x[2] = d.lit(64, stride);
}

void Machine::argument(StringRef reg, E value) {
  unsigned num;
  if (!reg.consume_front("W") || reg.getAsInteger(10, num) || num < 3 || num > 7 || d.width(value) != 32)
    throw std::runtime_error("arguments must be W3 to W7");
  // AAPCS64 leaves the upper half of a 32-bit argument unspecified.
  x[num] = d.concat(d.extract(x[num], 32, 32), value);
}

E Machine::load(uint64_t addr, unsigned bits) {
  E result = 0;
  for (unsigned i = 0; i < bits / 8; ++i) {
    uint64_t pos = addr + i;
    E byte;
    if (pos - BufferBase < buffer.size())
      byte = buffer[pos - BufferBase];
    else if (pos - BlockBase < block.size())
      byte = block[pos - BlockBase];
    else if (pos - SourceBase < source.size())
      byte = source[pos - SourceBase];
    else if (pos < StackTop && pos >= StackTop - StackSize) {
      auto it = stack.find(pos);
      if (it == stack.end()) error("uninitialised stack read at " + hexAddress(pos));
      byte = it->second;
    } else {
      int ro = image.byte(pos);
      if (ro < 0) error("out-of-bounds read at " + hexAddress(pos));
      byte = d.lit(8, ro);
    }
    result = i ? d.concat(byte, result) : byte;
  }
  return result;
}

void Machine::store(uint64_t addr, E value) {
  for (unsigned i = 0; i < d.width(value) / 8; ++i) {
    uint64_t pos = addr + i;
    E byte = d.extract(value, i * 8, 8);
    if (pos - BufferBase < buffer.size())
      buffer[pos - BufferBase] = byte;
    else if (pos - BlockBase < block.size())
      block[pos - BlockBase] = byte;
    else if (pos < StackTop && pos >= StackTop - StackSize)
      stack[pos] = byte;
    else if (pos - SourceBase < source.size())
      error("write to read-only source at " + hexAddress(pos));
    else
      error("out-of-bounds write at " + hexAddress(pos));
  }
}

void Machine::run(const std::string &symbol) {
  pc = image.symbol(symbol);
  for (unsigned count = 0; pc != ReturnPC; pc = next) {
    if (++count > 1000000) error("instruction limit exceeded");
    const auto &i = image.decode(pc);
    next = pc + 4;
    if (!scalar(*this, i) && !neon(*this, i))
      error("unsupported opcode " + i.op.str() + " (" + image.assembly(i, pc) + ")");
  }
  // AAPCS64 callers may keep live values in these.
  std::string clobbered;
  if (sp != d.lit(64, StackTop))
    clobbered += " SP";
  for (unsigned r = 19; r < 30; ++r)
    if (x[r] != d.undef(64, r))
      clobbered += " X" + std::to_string(r);
  for (unsigned r = 8; r < 16; ++r)
    if (d.extract(vec[r], 0, 64) != d.extract(d.undef(128, 32 + r), 0, 64))
      clobbered += " D" + std::to_string(r);
  if (!clobbered.empty())
    throw std::runtime_error(symbol + ": callee-saved registers not restored:" + clobbered);
}
