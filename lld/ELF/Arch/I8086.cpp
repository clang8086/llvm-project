//===- I8086.cpp - DOS tiny-model linking --------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "InputFiles.h"
#include "OutputSections.h"
#include "SymbolTable.h"
#include "Symbols.h"
#include "Target.h"
#include "llvm/Support/Endian.h"

using namespace llvm;
using namespace llvm::ELF;
using namespace llvm::support::endian;
using namespace lld;
using namespace lld::elf;

namespace {
class I8086 final : public TargetInfo {
public:
  explicit I8086(Ctx &ctx) : TargetInfo(ctx) {
    defaultImageBase = comBase;
    defaultCommonPageSize = defaultMaxPageSize = 1;
    trapInstr = {0xcc, 0xcc, 0xcc, 0xcc};
  }

  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override {
    switch (type) {
    case R_8086_NONE:
      return R_NONE;
    case R_8086_8:
    case R_8086_16:
    case R_8086_32:
      return R_ABS;
    case R_8086_PC8:
    case R_8086_PC16:
    case R_8086_PC32:
      return R_PC;
    default:
      Err(ctx) << getErrorLoc(ctx, loc) << "unsupported i8086 relocation "
               << type.v << " against " << &s;
      return R_NONE;
    }
  }

  int64_t getImplicitAddend(const uint8_t *buf, RelType type) const override {
    switch (type) {
    case R_8086_8:
    case R_8086_PC8:
      return SignExtend64<8>(*buf);
    case R_8086_16:
    case R_8086_PC16:
      return SignExtend64<16>(read16le(buf));
    case R_8086_32:
    case R_8086_PC32:
      return SignExtend64<32>(read32le(buf));
    default:
      return 0;
    }
  }

  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override {
    switch (rel.type) {
    case R_8086_8:
      checkIntUInt(ctx, loc, val, 8, rel);
      *loc = val;
      break;
    case R_8086_PC8:
      checkInt(ctx, loc, val, 8, rel);
      *loc = val;
      break;
    case R_8086_16:
      // Near pointer arithmetic wraps within the segment. Validate the
      // symbol itself before adding the displacement modulo 65536.
      checkIntUInt(ctx, loc, val - rel.addend, 16, rel);
      write16le(loc, val);
      break;
    case R_8086_PC16:
      // IP wraps at 16 bits, so a near call can reach the entire segment.
      write16le(loc, val);
      break;
    case R_8086_32:
    case R_8086_PC32:
      write32le(loc, val);
      break;
    default:
      llvm_unreachable("unexpected i8086 relocation");
    }
  }

  // A partial link may combine NASM REL and native RELA inputs for the
  // same output section. Expand implicit addends before LLD combines them
  // so section-symbol adjustments cannot overflow the original field.
  void initTargetSpecificSections() override {
    if (!ctx.arg.relocatable)
      return;
    using namespace llvm::object;
    for (InputSectionBase *sec : ctx.inputSections) {
      if (sec->type != SHT_REL || !sec->isLive())
        continue;
      auto *dest = cast<InputSection>(sec)->getRelocatedSection();
      auto bytes = dest->contentMaybeDecompress();
      auto rels = sec->getDataAs<ELF32LE::Rel>();
      auto *out = makeThreadLocalN<ELF32LE::Rela>(rels.size());
      for (auto [i, rel] : enumerate(rels)) {
        unsigned type = rel.getType(false);
        unsigned width;
        switch (type) {
        case R_8086_NONE:
          width = 0;
          break;
        case R_8086_8:
        case R_8086_PC8:
          width = 1;
          break;
        case R_8086_16:
        case R_8086_PC16:
          width = 2;
          break;
        case R_8086_32:
        case R_8086_PC32:
          width = 4;
          break;
        default:
          ErrAlways(ctx) << sec << ": unsupported i8086 relocation " << type;
          return;
        }
        if (uint64_t(rel.r_offset) + width > bytes.size()) {
          ErrAlways(ctx) << sec << ": relocation outside section";
          return;
        }
        out[i].r_offset = rel.r_offset;
        out[i].r_info = rel.r_info;
        out[i].r_addend =
            width ? getImplicitAddend(bytes.data() + rel.r_offset, type) : 0;
      }
      sec->type = SHT_RELA;
      sec->name = ctx.saver.save(".rela" + dest->name);
      sec->entsize = sizeof(*out);
      sec->size = rels.size() * sizeof(*out);
      sec->content_ = reinterpret_cast<const uint8_t *>(out);
    }
  }

  bool relaxOnce(int pass) const override;
};
} // namespace

void elf::setI8086TargetInfo(Ctx &ctx) { ctx.target.reset(new I8086(ctx)); }

// The entry must name a byte of loaded code. Use the same symbol for layout
// and emission so alignment changes cannot leave a stale displacement.
static Defined *entrySymbol(Ctx &ctx) {
  return dyn_cast_or_null<Defined>(ctx.symtab->find(ctx.arg.entry));
}

static bool needsZeroing(const OutputSection &sec) {
  return (sec.flags & SHF_ALLOC) && sec.type == SHT_NOBITS && sec.size;
}

bool I8086::relaxOnce(int) const {
  // Reserve one clear loop for the entire trailing BSS before sizing the jump.
  unsigned initSize = llvm::any_of(ctx.outputSections, [](OutputSection *sec) {
    return needsZeroing(*sec);
  }) ? 17 : 0;
  if (ctx.comInitSize != initSize) {
    ctx.comInitSize = initSize;
    return true;
  }
  Defined *entry = entrySymbol(ctx);
  if (!entry || ctx.comJumpSize == 3)
    return false;
  uint64_t addr = entry->getVA(ctx);
  uint64_t jump = comBase + ctx.comInitSize;
  if (addr == jump || (ctx.comJumpSize == 2 && addr <= jump + 2 + 127))
    return false;
  // Try the short jump first. Reserving it can move the destination across
  // an alignment boundary, so check the updated address on the next pass.
  ctx.comJumpSize = ctx.comJumpSize ? 3 : 2;
  return true;
}

void elf::checkComLayout(Ctx &ctx) {
  for (OutputSection *sec : ctx.outputSections) {
    if (!(sec->flags & SHF_ALLOC) || !sec->size)
      continue;
    if (sec->addr < comBase + getHeaderSize(ctx) || sec->addr >= 0x10000 ||
        sec->size > 0x10000 - sec->addr)
      ErrAlways(ctx) << "section " << sec->name
                     << " does not fit in the DOS COM segment";
    if (sec->flags & SHF_TLS)
      ErrAlways(ctx) << "DOS COM does not support TLS";
  }
  Defined *entry = entrySymbol(ctx);
  if (!entry) {
    ErrAlways(ctx) << "cannot find DOS COM entry symbol " << ctx.arg.entry;
    return;
  }
  OutputSection *sec = entry->getOutputSection();
  if (!sec || !(sec->flags & SHF_EXECINSTR) || !(sec->flags & SHF_ALLOC) ||
      sec->type == SHT_NOBITS || entry->getVA(ctx) - sec->addr >= sec->size)
    ErrAlways(ctx) << "DOS COM entry " << ctx.arg.entry
                   << " must point into executable code";
}

void elf::writeComEntry(Ctx &ctx) {
  uint8_t *out = ctx.bufferStart;
  if (ctx.comInitSize) {
    // DOS sets ES to the program segment. Preserve the entry registers,
    // including the FCB status in AX, and leave the direction flag clear.
    *out++ = 0x50; // push ax
    *out++ = 0x51; // push cx
    *out++ = 0x57; // push di
    *out++ = 0xfc; // cld
    *out++ = 0x31; // xor ax, ax
    *out++ = 0xc0;
    uint64_t start = 0;
    uint64_t end = 0;
    for (const OutputSection *sec : ctx.outputSections) {
      if (!needsZeroing(*sec))
        continue;
      if (!start)
        start = sec->addr;
      end = sec->addr + sec->size;
    }
    *out++ = 0xbf; // mov di, address
    write16le(out, start);
    out += 2;
    *out++ = 0xb9; // mov cx, size
    write16le(out, end - start);
    out += 2;
    *out++ = 0xf3; // rep stosb
    *out++ = 0xaa;
    *out++ = 0x5f; // pop di
    *out++ = 0x59; // pop cx
    *out++ = 0x58; // pop ax
    assert(out == ctx.bufferStart + ctx.comInitSize);
  }
  if (!ctx.comJumpSize)
    return;
  uint64_t disp = entrySymbol(ctx)->getVA(ctx) - comBase - getHeaderSize(ctx);
  if (ctx.comJumpSize == 2) {
    out[0] = 0xeb;
    out[1] = disp;
  } else {
    out[0] = 0xe9;
    write16le(out + 1, disp);
  }
}
