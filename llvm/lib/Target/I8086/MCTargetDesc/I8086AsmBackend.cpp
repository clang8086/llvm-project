//===-- I8086AsmBackend.cpp - Intel 8086 MC support ----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Codec.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCValue.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;
using namespace llvm::I8086;

namespace {
// Keep full addends even when the relocated field is only a single byte.
class Writer final : public MCELFObjectTargetWriter {
public:
  Writer()
      : MCELFObjectTargetWriter(false, ELF::ELFOSABI_NONE, ELF::EM_8086, true) {
  }
  unsigned getRelocType(const MCFixup &Fixup, const MCValue &,
                        bool PC) const override {
    switch (Fixup.getKind()) {
    case FK_Data_1:
      return PC ? ELF::R_8086_PC8 : ELF::R_8086_8;
    case FK_Data_2:
      return PC ? ELF::R_8086_PC16 : ELF::R_8086_16;
    case FK_Data_4:
      return PC ? ELF::R_8086_PC32 : ELF::R_8086_32;
    default:
      getContext().reportError(Fixup.getLoc(), "unsupported relocation");
      return ELF::R_8086_NONE;
    }
  }
};
class Backend final : public MCAsmBackend {
public:
  Backend() : MCAsmBackend(endianness::little) {}
  std::unique_ptr<MCObjectTargetWriter>
  createObjectTargetWriter() const override {
    return std::make_unique<Writer>();
  }
  bool mayNeedRelaxation(unsigned Opcode, ArrayRef<MCOperand> Ops,
                         const MCSubtargetInfo &) const override {
    return Opcode == JMPs && !Ops[ForceShort].getImm() && Ops[Imm].isExpr();
  }
  bool fixupNeedsRelaxationAdvanced(const MCFragment &, const MCFixup &,
                                    const MCValue &, uint64_t Value,
                                    bool Resolved) const override {
    return !Resolved || !isInt<8>(Value);
  }
  void relaxInstruction(MCInst &MI, const MCSubtargetInfo &) const override {
    MI.setOpcode(JMP);
  }
  void applyFixup(const MCFragment &F, const MCFixup &Fixup,
                  const MCValue &Target, uint8_t *Data, uint64_t Value,
                  bool Resolved) override {
    unsigned N = getFixupKindInfo(Fixup.getKind()).TargetSize / 8;
    if (Fixup.isPCRel() && Target.isAbsolute()) {
      // The emitter subtracted the field width for ELF's PC-relative bias.
      // Check the original destination, not the displacement (IP can wrap).
      uint64_t Dest = uint64_t(Target.getConstant()) + N;
      if (!isInt<16>(Dest) && !isUInt<16>(Dest)) {
        getContext().reportError(Fixup.getLoc(),
                                 "branch destination out of range");
        return;
      }
    }
    maybeAddReloc(F, Fixup, Target, Value, Resolved);
    if (Resolved && Fixup.isPCRel() && N == 1 && !isInt<8>(Value))
      getContext().reportError(Fixup.getLoc(), "short branch out of range");
    if (Resolved && !Fixup.isPCRel() && (N == 1 || N == 2) &&
        !isIntN(N * 8, Value) && !isUIntN(N * 8, Value))
      getContext().reportError(Fixup.getLoc(), "value out of range for " +
                                                   Twine(N * 8) + "-bit field");
    for (unsigned J = 0; J < N; ++J)
      Data[J] |= Value >> (8 * J);
  }
  bool writeNopData(raw_ostream &OS, uint64_t Count,
                    const MCSubtargetInfo *) const override {
    while (Count--)
      OS << char(0x90);
    return true;
  }
};
} // namespace
namespace llvm::I8086 {
void registerBackend(Target &T) {
  TargetRegistry::RegisterMCAsmBackend(
      T,
      [](const Target &, const MCSubtargetInfo &, const MCRegisterInfo &,
         const MCTargetOptions &) -> MCAsmBackend * { return new Backend(); });
}
} // namespace llvm::I8086
