//===-- I8086AsmPrinter.cpp - Intel 8086 code generation ------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/I8086Codec.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

namespace {
class I8086AsmPrinter final : public AsmPrinter {
public:
  static char ID;
  I8086AsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "I8086 Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override {
    const MCRegisterInfo *MRI = OutContext.getRegisterInfo();
    I8086::Encoding Encoding;
    unsigned Opcode = MI->getOpcode();
    switch (Opcode) {
    case I8086::MOVri16:
      Encoding.Bits = MRI->getEncodingValue(MI->getOperand(0).getReg());
      Encoding.Immediate = MCOperand::createImm(MI->getOperand(1).getImm());
      break;
    case I8086::MOVrr16:
      Opcode = I8086::MOVrm16;
      Encoding.ModRMByte =
          0xc0 | (MRI->getEncodingValue(MI->getOperand(1).getReg()) << 3) |
          MRI->getEncodingValue(MI->getOperand(0).getReg());
      break;
    case I8086::RET:
      break;
    default:
      report_fatal_error("unsupported I8086 instruction");
    }
    MCInst Inst;
    Encoding.build(Inst, Opcode);
    EmitToStreamer(*OutStreamer, Inst);
  }
};
} // namespace

char I8086AsmPrinter::ID = 0;

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086AsmPrinter() {
  RegisterAsmPrinter<I8086AsmPrinter> X(getTheI8086Target());
}
