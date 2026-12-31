//===-- I8086Disassembler.cpp - Intel 8086 MC support
//----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/I8086Codec.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;
using namespace llvm::I8086;

namespace {
class I8086Disassembler final : public MCDisassembler {
public:
  I8086Disassembler(const MCSubtargetInfo &STI, MCContext &Ctx)
      : MCDisassembler(STI, Ctx) {}
  DecodeStatus getInstruction(MCInst &MI, uint64_t &Size,
                              ArrayRef<uint8_t> Bytes, uint64_t,
                              raw_ostream &) const override {
    Size = 0;
    Encoding E;
    unsigned Pos = 0;
    while (Pos < Bytes.size()) {
      unsigned V = Bytes[Pos];
      if ((V & 0xe7) == 0x26 && !E.SegmentPrefix)
        E.SegmentPrefix = V;
      else if ((V == 0xf0 || V == 0xf2 || V == 0xf3) && !E.GroupPrefix)
        E.GroupPrefix = V;
      else
        break;
      ++Pos;
    }
    if (Pos == Bytes.size())
      return Fail;
    unsigned Op = Bytes[Pos++];
    for (const Form &F : forms()) {
      if ((Op & F.mask()) != F.Byte || (Op == 0x90 && F.ID != NOP) ||
          Op == 0x0f)
        continue;
      E.Bits = Op - F.Byte;
      if (F.hasRM()) {
        if (Pos >= Bytes.size())
          return Fail;
        E.ModRMByte = Bytes[Pos];
        unsigned R = (E.ModRMByte >> 3) & 7;
        if (F.Ext < 8 && F.Ext != R)
          continue;
        if ((F.A == Seg || F.B == Seg) && (R > 3 || (F.A == Seg && R == 1)))
          return Fail;
        if (E.ModRMByte >= 192 && (F.B == Mem || F.A == FarMem))
          return Fail;
        ++Pos;
      }
      if (E.size(F) > Bytes.size())
        return Fail;
      auto read = [&](unsigned N, bool Signed) {
        unsigned V = 0;
        for (unsigned J = 0; J < N; ++J)
          V |= unsigned(Bytes[Pos++]) << (8 * J);
        return MCOperand::createImm(Signed && N ? SignExtend64(V, N * 8)
                                                : int64_t(V));
      };
      E.Displacement = read(dispSize(F, E.ModRMByte), E.ModRMByte >= 64);
      E.Immediate = read(F.immSize(), F.relative() || F.B == Signed8);
      if (F.A == Ten && E.Immediate.getImm() != 10)
        return Fail;
      if (F.A == FarPtr)
        E.Segment = read(2, false);
      E.build(MI, F.ID);
      Size = Pos;
      return Success;
    }
    return Fail;
  }
};
} // namespace
extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086Disassembler() {
  TargetRegistry::RegisterMCDisassembler(
      getTheI8086Target(),
      [](const Target &, const MCSubtargetInfo &STI, MCContext &Ctx)
          -> MCDisassembler * { return new I8086Disassembler(STI, Ctx); });
}
