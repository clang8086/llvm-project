//===-- I8086AsmParser.cpp - Intel 8086 target ---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/I8086MCTargetDesc.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCParser/MCParsedAsmOperand.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

#define DEBUG_TYPE "i8086-asm-parser"

namespace {
class I8086Operand final : public MCParsedAsmOperand {
  std::string Token;
  SMLoc Loc;

public:
  I8086Operand(StringRef Name, SMLoc Loc) : Token(Name.lower()), Loc(Loc) {}
  bool isToken() const override { return true; }
  StringRef getToken() const { return Token; }
  bool isImm() const override { return false; }
  bool isMem() const override { return false; }
  bool isReg() const override { return false; }
  MCRegister getReg() const override { llvm_unreachable("expected register"); }
  void addRegOperands(MCInst &, unsigned) const {
    llvm_unreachable("expected register");
  }
  SMLoc getStartLoc() const override { return Loc; }
  SMLoc getEndLoc() const override {
    return SMLoc::getFromPointer(Loc.getPointer() + Token.size());
  }
  void print(raw_ostream &OS, const MCAsmInfo &) const override { OS << Token; }
};

class I8086AsmParser final : public MCTargetAsmParser {
#define GET_ASSEMBLER_HEADER
#include "I8086GenAsmMatcher.inc"

public:
  I8086AsmParser(const MCSubtargetInfo &STI, MCAsmParser &Parser,
                 const MCInstrInfo &MII)
      : MCTargetAsmParser(STI, MII) {
    MCAsmParserExtension::Initialize(Parser);
    setAvailableFeatures(ComputeAvailableFeatures(STI.getFeatureBits()));
  }

  ParseStatus tryParseRegister(MCRegister &Reg, SMLoc &Start,
                               SMLoc &End) override {
    return ParseStatus::NoMatch;
  }
  bool parseRegister(MCRegister &, SMLoc &, SMLoc &) override {
    return Error(getTok().getLoc(), "expected register");
  }

  bool parseInstruction(ParseInstructionInfo &, StringRef Name, SMLoc Loc,
                        OperandVector &Operands) override {
    Operands.push_back(std::make_unique<I8086Operand>(Name, Loc));
    if (!getParser().getTok().is(AsmToken::EndOfStatement))
      return Error(getTok().getLoc(), "unexpected operand");
    return parseEOL();
  }

  bool matchAndEmitInstruction(SMLoc Loc, unsigned &Opcode,
                               OperandVector &Operands, MCStreamer &Out,
                               uint64_t &ErrorInfo,
                               bool MatchingInlineAsm) override {
    MCInst Inst;
    if (MatchInstructionImpl(Operands, Inst, ErrorInfo, MatchingInlineAsm) !=
        Match_Success)
      return Error(Loc, "invalid instruction mnemonic");
    Opcode = Inst.getOpcode();
    Inst.setLoc(Loc);
    Out.emitInstruction(Inst, getSTI());
    return false;
  }
};
} // namespace

#define GET_MATCHER_IMPLEMENTATION
#include "I8086GenAsmMatcher.inc"

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086AsmParser() {
  RegisterMCAsmParser<I8086AsmParser> X(getTheI8086Target());
}
