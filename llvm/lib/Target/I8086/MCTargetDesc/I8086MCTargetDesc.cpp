//===-- I8086MCTargetDesc.cpp - Intel 8086 target
//---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Codec.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/MC/MCAsmInfoELF.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCFixup.h"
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
  bool isValidUnquotedName(StringRef Name) const override {
    if (I8086::registerCode(Name) != -1 || Name == "$" ||
        (!Name.empty() && isDigit(Name.front())))
      return false;
    for (StringRef Word : {"short", "near", "far", "byte", "word", "disp"})
      if (Name.equals_insensitive(Word))
        return false;
    return MCAsmInfoELF::isValidUnquotedName(Name);
  }

  explicit I8086MCAsmInfo(const MCTargetOptions &Options)
      : MCAsmInfoELF(Options) {
    CodePointerSize = 2;
    MaxInstLength = 7; // Segment prefix, opcode, ModR/M, displacement and immediate.
    DollarIsPC = true;
    CalleeSaveStackSlotSize = 2;
    CommentString = ";";
    SeparatorString = "{";
  }
};

class I8086InstPrinter final : public MCInstPrinter {
public:
  using MCInstPrinter::MCInstPrinter;
  std::pair<const char *, uint64_t>
  getMnemonic(const MCInst &MI) const override {
    return {I8086::lookupForm(MI.getOpcode())->name().data(), 0};
  }
  void printInst(const MCInst *MI, uint64_t, StringRef Annot,
                 const MCSubtargetInfo &, raw_ostream &OS) override {
    I8086::print(*MI, OS, MAI);
    printAnnotation(OS, Annot);
  }
};
class I8086MCCodeEmitter final : public MCCodeEmitter {
  MCContext &Ctx;

public:
  explicit I8086MCCodeEmitter(MCContext &Ctx) : Ctx(Ctx) {}
  void encodeInstruction(const MCInst &MI, SmallVectorImpl<char> &CB,
                         SmallVectorImpl<MCFixup> &Fixups,
                         const MCSubtargetInfo &) const override {
    using namespace I8086;
    const Form &F = *lookupForm(MI.getOpcode());
    auto get = [&](unsigned N) { return MI.getOperand(N).getImm(); };
    auto field = [&](unsigned N, unsigned Width, bool Relative = false) {
      if (!Width)
        return;
      const auto &O = MI.getOperand(N);
      if (O.isExpr()) {
        const MCExpr *Expr = O.getExpr();
        // ELF PC-relative relocations use the field address, not the next IP.
        if (Relative)
          Expr = MCBinaryExpr::create(MCBinaryExpr::Sub, Expr,
                                      MCConstantExpr::create(Width, Ctx), Ctx,
                                      MI.getLoc());
        Fixups.push_back(MCFixup::create(
            CB.size(), Expr, MCFixup::getDataKindForSize(Width), Relative));
        CB.append(Width, 0);
      } else
        for (unsigned J = 0; J < Width; ++J)
          CB.push_back(get(N) >> (8 * J));
    };
    if (get(Prefix))
      CB.push_back(get(Prefix));
    if (get(Override))
      CB.push_back(get(Override));
    CB.push_back(F.Byte | get(OpBits));
    if (F.hasRM())
      CB.push_back(get(ModRM));
    field(Disp, dispSize(F, get(ModRM)));
    field(Imm, F.immSize(), F.relative());
    if (F.A == FarPtr)
      field(FarSegment, 2);
  }
};
} // namespace

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086TargetMC() {
  Target &T = getTheI8086Target();
  I8086::registerBackend(T);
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
      T, [](const MCInstrInfo &, MCContext &Ctx) -> MCCodeEmitter * {
        return new I8086MCCodeEmitter(Ctx);
      });
}
