//===-- I8086AsmPrinter.cpp - Intel 8086 code generation ------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Subtarget.h"
#include "MCTargetDesc/I8086Codec.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

namespace {
// Use the same forms for branch layout and emission. Symbolic operands
// affect the fixups but not the size of these instructions.
unsigned lowerEncoding(const MachineInstr *MI, I8086::Encoding &Encoding) {
  const auto *MRI = MI->getMF()->getSubtarget().getRegisterInfo();
  unsigned Opcode = MI->getOpcode();
  if (Opcode == I8086::MOVrr8 || Opcode == I8086::MOVrr16)
    Opcode = Opcode == I8086::MOVrr8 ? I8086::MOVrm8 : I8086::MOVrm16;

  bool IsSpill = Opcode == I8086::Spill8 || Opcode == I8086::Spill16 ||
                 Opcode == I8086::Reload8 || Opcode == I8086::Reload16;
  if (IsSpill) {
    bool Byte = Opcode == I8086::Spill8 || Opcode == I8086::Reload8;
    if (MI->mayLoad())
      Opcode = Byte ? I8086::MOVmr8 : I8086::MOVmr16;
    else
      Opcode = Byte ? I8086::MOVrm8 : I8086::MOVrm16;
  }
  const I8086::Form *Form = I8086::lookupForm(Opcode);
  if (!Form)
    report_fatal_error("unsupported I8086 instruction");
  auto Reg = [&](unsigned I) {
    return MRI->getEncodingValue(MI->getOperand(I).getReg());
  };
  if (Form->A == I8086::Op8 || Form->A == I8086::Op16) {
    Encoding.Bits = Reg(0);
  } else if (Opcode == I8086::LEA || MI->mayLoad() || MI->mayStore()) {
    const MachineOperand &Addr = MI->getOperand(MI->mayStore() ? 0 : 1);
    unsigned RM;
    if (IsSpill || Opcode == I8086::LEA) {
      int64_t Offset = Addr.getImm();
      // Frame index elimination selects the implicit BP or DI base.
      unsigned Base = MI->implicit_operands().begin()->getReg() == I8086::DI ? 5 : 6;
      RM = (isInt<8>(Offset) ? 0x40 : 0x80) | Base;
      Encoding.Displacement = MCOperand::createImm(Offset);
    } else {
      // The 8086 uses r/m 4, 5 and 7 for [si], [di] and [bx].
      RM = Addr.getReg() == I8086::BX ? 7 : Addr.getReg() == I8086::SI ? 4 : 5;
    }
    Encoding.ModRMByte = (Reg(MI->mayStore() ? 1 : 0) << 3) | RM;
  } else if (Form->hasRM()) {
    // The tied source of a two-address operation is implicit in ModR/M.
    unsigned RHS = MI->isRegTiedToUseOperand(0) ? 2 : 1;
    unsigned Field = Form->Ext;
    if (Form->B == I8086::R8 || Form->B == I8086::R16)
      Field = Reg(RHS);
    else if (Form->immSize()) {
      Encoding.Immediate = MCOperand::createImm(MI->getOperand(RHS).getImm());
      // Match the assembler's shorter accumulator encodings, including
      // the opcode tie-break for a sign-extended byte immediate.
      if (Reg(0) == 0) {
        auto Acc = Form->A == I8086::RM8 ? I8086::Acc8 : I8086::Acc16;
        for (const I8086::Form &Candidate : I8086::forms())
          if (Candidate.A == Acc && Candidate.Name == Form->Name) {
            Opcode = Candidate.ID;
            break;
          }
      }
    }
    Encoding.ModRMByte = 0xc0 | (Field << 3) | Reg(0);
  }
  return Opcode;
}

class I8086AsmPrinter final : public AsmPrinter {
public:
  static char ID;
  I8086AsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "I8086 Assembly Printer"; }

  MCOperand lowerImmediate(const MachineOperand &MO) {
    if (MO.isImm())
      return MCOperand::createImm(MO.getImm());
    if (MO.isJTI())
      return MCOperand::createExpr(
          MCSymbolRefExpr::create(GetJTISymbol(MO.getIndex()), OutContext));
    const MCSymbol *Sym;
    if (MO.isGlobal())
      Sym = getSymbol(MO.getGlobal());
    else if (MO.isBlockAddress())
      Sym = GetBlockAddressSymbol(MO.getBlockAddress());
    else
      Sym = GetExternalSymbolSymbol(MO.getSymbolName());
    const MCExpr *Symbol = MCSymbolRefExpr::create(Sym, OutContext);
    if (MO.getOffset())
      Symbol = MCBinaryExpr::createAdd(
          Symbol, MCConstantExpr::create(MO.getOffset(), OutContext),
          OutContext);
    return MCOperand::createExpr(Symbol);
  }

  bool PrintAsmMemoryOperand(const MachineInstr *MI, unsigned OpNo,
                             const char *ExtraCode, raw_ostream &OS) override {
    if ((ExtraCode && *ExtraCode) || !MI->getOperand(OpNo).isReg())
      return true;
    OS << '[';
    PrintAsmOperand(MI, OpNo, nullptr, OS);
    OS << ']';
    return false;
  }

  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &OS) override {
    if (ExtraCode && *ExtraCode)
      return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, OS);
    const MachineOperand &MO = MI->getOperand(OpNo);
    if (MO.isReg())
      OS << MI->getMF()->getSubtarget().getRegisterInfo()->getRegAsmName(
          MO.getReg());
    else if (MO.isImm())
      OS << MO.getImm();
    else if (MO.isGlobal())
      PrintSymbolOperand(MO, OS);
    else
      return true;
    return false;
  }

  void emitInlineAsmEnd(const MCSubtargetInfo &, const MCSubtargetInfo *,
                        const MachineInstr *MI) override {
    if (!MI)
      return;
    StringRef Asm = MI->getOperand(0).getSymbolName();
    while (!Asm.empty()) {
      auto [Line, Rest] = Asm.split('\n');
      Asm = Rest;
      auto [Code, Comment] = Line.split(';');
      if (Code.trim().empty() || Comment.trim().empty())
        continue;
      const MDNode *Loc = MI->getLocCookieMD();
      uint64_t Cookie = Loc ? mdconst::extract<ConstantInt>(Loc->getOperand(0))
                                  ->getZExtValue()
                            : 0;
      MI->getMF()->getFunction().getContext().diagnose(DiagnosticInfoInlineAsm(
          Cookie, "semicolon starts a comment in 8086 inline asm; use a newline "
                  "between instructions", DS_Warning));
      break;
    }
  }

  void emitInstruction(const MachineInstr *MI) override {
    I8086::Encoding Encoding;
    unsigned Opcode = lowerEncoding(MI, Encoding);
    if (MI->isBranch() && !MI->isIndirectBranch())
      Encoding.Immediate = MCOperand::createExpr(MCSymbolRefExpr::create(
          MI->getOperand(0).getMBB()->getSymbol(), OutContext));
    else if (Opcode == I8086::CALL)
      Encoding.Immediate = lowerImmediate(MI->getOperand(0));
    else if (Opcode == I8086::MOVri8 || Opcode == I8086::MOVri16)
      Encoding.Immediate = lowerImmediate(MI->getOperand(1));
    MCInst Inst;
    Encoding.build(Inst, Opcode);
    EmitToStreamer(*OutStreamer, Inst);
  }
};
} // namespace

unsigned I8086InstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  if (MI.isMetaInstruction())
    return 0;
  if (MI.isInlineAsm()) {
    StringRef Asm = MI.getOperand(0).getSymbolName();
    // Repetition directives can expand beyond the reach of a short branch
    // regardless of the number of source lines.
    if (Asm.contains(".fill") || Asm.contains(".rept"))
      return 128;
    return getInlineAsmLength(Asm.data(), MI.getMF()->getTarget().getMCAsmInfo(),
                              &MI.getMF()->getSubtarget());
  }
  I8086::Encoding Encoding;
  unsigned Opcode = lowerEncoding(&MI, Encoding);
  return Encoding.size(*I8086::lookupForm(Opcode));
}

char I8086AsmPrinter::ID = 0;

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086AsmPrinter() {
  RegisterAsmPrinter<I8086AsmPrinter> X(getTheI8086Target());
}
