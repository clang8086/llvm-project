//===-- I8086MCTargetDesc.cpp - Intel 8086 target
//---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086MCTargetDesc.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/MC/MCAsmInfoELF.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCInstPrinter.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

#define GET_INSTRINFO_MC_DESC
#include "I8086GenInstrInfo.inc"
#define GET_REGINFO_MC_DESC
#include "I8086GenRegisterInfo.inc"
#define GET_SUBTARGETINFO_MC_DESC
#include "I8086GenSubtargetInfo.inc"

namespace {
class I8086MCAsmInfo final : public MCAsmInfoELF {
public:
  explicit I8086MCAsmInfo(const MCTargetOptions &Options)
      : MCAsmInfoELF(Options) {
    CodePointerSize = 2;
    CalleeSaveStackSlotSize = 2;
    CommentString = ";";
    SeparatorString = "{";
  }
};

class I8086InstPrinter final : public MCInstPrinter {
public:
  using MCInstPrinter::MCInstPrinter;
  std::pair<const char *, uint64_t>
  getMnemonic(const MCInst &MI) const override;
  void printInstruction(const MCInst *MI, uint64_t Address, raw_ostream &OS);
  static const char *getRegisterName(MCRegister Reg);

  void printInst(const MCInst *MI, uint64_t Address, StringRef Annot,
                 const MCSubtargetInfo &STI, raw_ostream &OS) override {
    printInstruction(MI, Address, OS);
    printAnnotation(OS, Annot);
  }
};

class I8086MCCodeEmitter final : public MCCodeEmitter {
  const MCInstrInfo &MII;

public:
  explicit I8086MCCodeEmitter(const MCInstrInfo &MII) : MII(MII) {}
  void encodeInstruction(const MCInst &MI, SmallVectorImpl<char> &CB,
                         SmallVectorImpl<MCFixup> &Fixups,
                         const MCSubtargetInfo &STI) const override {
    const MCInstrDesc &Desc = MII.get(MI.getOpcode());
    if (Desc.getSize() != 1)
      reportUnsupportedInst(MI);
    CB.push_back(static_cast<char>(Desc.TSFlags & 0xff));
  }
};
} // namespace

#include "I8086GenAsmWriter.inc"

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086TargetMC() {
  Target &T = getTheI8086Target();
  TargetRegistry::RegisterMCAsmInfo(
      T,
      [](const MCRegisterInfo &, const Triple &, const MCTargetOptions &Opts)
          -> MCAsmInfo * { return new I8086MCAsmInfo(Opts); });
  TargetRegistry::RegisterMCInstrInfo(T, [] {
    auto *Info = new MCInstrInfo();
    InitI8086MCInstrInfo(Info);
    return Info;
  });
  TargetRegistry::RegisterMCRegInfo(T, [](const Triple &) {
    auto *Info = new MCRegisterInfo();
    InitI8086MCRegisterInfo(Info, 0);
    return Info;
  });
  TargetRegistry::RegisterMCSubtargetInfo(
      T, [](const Triple &TT, StringRef CPU, StringRef FS) {
        return createI8086MCSubtargetInfoImpl(TT, CPU, CPU, FS);
      });
  TargetRegistry::RegisterMCInstPrinter(
      T,
      [](const Triple &, unsigned Variant, const MCAsmInfo &MAI,
         const MCInstrInfo &MII, const MCRegisterInfo &MRI) -> MCInstPrinter * {
        return Variant == 0 ? new I8086InstPrinter(MAI, MII, MRI) : nullptr;
      });
  TargetRegistry::RegisterMCCodeEmitter(
      T, [](const MCInstrInfo &MII, MCContext &) -> MCCodeEmitter * {
        return new I8086MCCodeEmitter(MII);
      });
}
