//===-- I8086AsmParser.cpp - Intel 8086 target ---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/I8086Codec.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCParser/AsmLexer.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;
using namespace llvm::I8086;

namespace {
// Hardware numbering within the byte, word and segment register banks.
constexpr unsigned RegIDs[] = {AL, CL, DL, BL, AH, CH, DH, BH, AX, CX,
                               DX, BX, SP, BP, SI, DI, ES, CS, SS, DS};
static_assert(std::size(RegIDs) == std::size(Registers));

struct Operand {
  enum { Empty, Reg, Memory, Number, Pointer } Type = Empty;
  enum { Default, Near, Far, Short } Distance = Default;
  bool RawDisp = false;
  unsigned Width = 0, Code = 0;
  MCOperand Value = MCOperand::createImm(0), Segment = Value;
  bool is(int V) const { return Value.isImm() && Value.getImm() == V; }
};

bool fits(const MCOperand &V, unsigned Width) {
  return V.isExpr() || isIntN(Width, V.getImm()) || isUIntN(Width, V.getImm());
}

bool match(Kind K, const Operand &O, Encoding &E) {
  unsigned R = O.Code;
  if (O.RawDisp && K != Rel8 && K != Rel16)
    return false;
  if (O.Distance == Operand::Short && K != Rel8)
    return false;
  if (O.Distance == Operand::Near && K != Rel16 && K != RM16)
    return false;
  if (O.Distance == Operand::Far && K != FarMem && K != FarPtr)
    return false;
  switch (K) {
  case None:
    return O.Type == Operand::Empty;
  case Ten:
    E.Immediate = MCOperand::createImm(10);
    return O.Type == Operand::Empty || (O.Type == Operand::Number && O.is(10));
  case One:
    return O.Type == Operand::Number && O.is(1);
  case Escape:
    if (O.Type != Operand::Number || !O.Value.isImm() ||
        !isUInt<6>(O.Value.getImm()))
      return false;
    E.Bits = O.Value.getImm() >> 3;
    E.ModRMByte |= (O.Value.getImm() & 7) << 3;
    return true;
  case FarPtr:
    E.Segment = O.Segment;
    E.Immediate = O.Value;
    return O.Type == Operand::Pointer && fits(E.Segment, 16) &&
           fits(E.Immediate, 16);
  case Rel8:
  case Rel16:
  case I8:
  case I16:
  case Signed8:
    if (O.Type != Operand::Number)
      return false;
    E.Immediate = O.Value;
    if (K == Rel8 || K == Rel16) {
      E.Short = O.Distance == Operand::Short;
      return !O.Width && (E.Immediate.isExpr() ||
                          isIntN(K == Rel8 ? 8 : 16, E.Immediate.getImm()));
    }
    if (K == Signed8) {
      if (!E.Immediate.isImm() || !fits(E.Immediate, 16) ||
          !isInt<8>(int16_t(E.Immediate.getImm())))
        return false;
      E.Immediate = MCOperand::createImm(int16_t(E.Immediate.getImm()));
      return true;
    }
    return (!O.Width || O.Width == (K == I8 ? 8 : 16)) &&
           fits(E.Immediate, K == I8 ? 8 : 16);
  case RM8:
  case RM16:
  case Mem:
  case FarMem:
  case Addr8:
  case Addr16:
  case AnyRM: {
    if ((K == FarMem) != (O.Distance == Operand::Far))
      return false;
    bool Byte = K == RM8 || K == Addr8;
    if (O.Width && O.Width != (Byte ? 8 : 16))
      return false;
    if (O.Type == Operand::Reg && (K == RM8 || K == RM16 || K == AnyRM)) {
      if (R / 8 != unsigned(!Byte))
        return false;
      E.ModRMByte |= 0xc0 | (R & 7);
      return true;
    }
    if (O.Type != Operand::Memory || !fits(O.Value, 16))
      return false;
    E.Displacement = O.Value;
    if (K == Addr8 || K == Addr16)
      return R == 8;
    if (R == 8) {
      E.ModRMByte |= 6;
      return true;
    }
    E.ModRMByte |= R;
    if (O.is(0) && R != 6)
      return true;
    if (E.Displacement.isImm() && isInt<8>(int16_t(E.Displacement.getImm()))) {
      E.ModRMByte |= 64;
      E.Displacement = MCOperand::createImm(int16_t(E.Displacement.getImm()));
    } else
      E.ModRMByte |= 128;
    return true;
  }
  default:
    break;
  }
  if (O.Type != Operand::Reg)
    return false;
  switch (K) {
  case R8:
  case R16:
    E.ModRMByte |= (R & 7) << 3;
    return R / 8 == unsigned(K == R16);
  case Op8:
  case Op16:
    E.Bits = R & 7;
    return R / 8 == unsigned(K == Op16);
  case Seg:
    E.ModRMByte |= (R & 3) << 3;
    return R >= 16;
  case OpSeg:
    E.Bits = (R & 3) << 3;
    return R >= 16;
  case Acc8:
    return R == 0;
  case Acc16:
    return R == 8;
  case Count:
    return R == 1;
  case Port:
    return R == 10;
  default:
    llvm_unreachable("unknown operand kind");
  }
}

StringRef canonical(StringRef Name) {
  return StringSwitch<StringRef>(Name)
      .Case("sal", "shl")
      .Case("xlatb", "xlat")
      .Case("retn", "ret")
      .Case("loopz", "loope")
      .Case("loopnz", "loopne")
      .Cases({"jc", "jnae"}, "jb")
      .Cases({"jnb", "jnc"}, "jae")
      .Case("jz", "je")
      .Case("jnz", "jne")
      .Case("jna", "jbe")
      .Case("jnbe", "ja")
      .Case("jpe", "jp")
      .Case("jpo", "jnp")
      .Case("jnge", "jl")
      .Case("jnl", "jge")
      .Case("jng", "jle")
      .Case("jnle", "jg")
      .Default(Name);
}

class I8086AsmParser final : public MCTargetAsmParser {
  MCInst Pending;
  SMLoc loc() { return getTok().getLoc(); }
  StringRef token() { return getTok().getString(); }
  bool take(StringRef S) {
    if (!token().equals_insensitive(S))
      return false;
    Lex();
    return true;
  }
  MCOperand value(const MCExpr *Expr) {
    int64_t N;
    return Expr->evaluateAsAbsolute(N) ? MCOperand::createImm(N)
                                       : MCOperand::createExpr(Expr);
  }
  bool memory(Operand &O, Encoding &E) {
    O.Type = Operand::Memory;
    int Base = -1, Index = -1;
    const MCExpr *D = nullptr;
    bool First = true;
    do {
      bool Minus = parseOptionalToken(AsmToken::Minus);
      if (!Minus && !parseOptionalToken(AsmToken::Plus) && !First)
        return Error(loc(), "expected '+' or '-'");
      int R = registerCode(token());
      if (R == -2)
        return Error(loc(), "invalid 8086 register");
      if (R >= 16 && First && !Minus && !E.SegmentPrefix) {
        E.SegmentPrefix = 0x26 + 8 * (R - 16);
        Lex();
        if (parseToken(AsmToken::Colon, "expected ':'"))
          return true;
        continue;
      }
      First = false;
      if (R >= 0) {
        if (Minus)
          return Error(loc(), "cannot subtract register");
        if ((RegIDs[R] == BX || RegIDs[R] == BP) && Base < 0)
          Base = R;
        else if ((RegIDs[R] == SI || RegIDs[R] == DI) && Index < 0)
          Index = R;
        else
          return Error(loc(), "invalid 8086 address");
        Lex();
      } else {
        const MCExpr *Term;
        SMLoc End;
        if (getParser().parsePrimaryExpr(Term, End))
          return true;
        // Keep additive terms separate so registers can occur on either
        // side of the displacement. Multiplication binds within a term.
        while (parseOptionalToken(AsmToken::Star)) {
          const MCExpr *Factor;
          if (getParser().parsePrimaryExpr(Factor, End))
            return true;
          Term = MCBinaryExpr::createMul(Term, Factor, getContext());
        }
        if (!D)
          D = Minus ? MCUnaryExpr::createMinus(Term, getContext()) : Term;
        else if (Minus)
          D = MCBinaryExpr::createSub(D, Term, getContext());
        else
          D = MCBinaryExpr::createAdd(D, Term, getContext());
      }
    } while (!getTok().is(AsmToken::RBrac));
    if (First)
      return Error(loc(), "expected address");
    Lex();
    if (D)
      O.Value = value(D);
    // BP selects SS. All other ordinary effective addresses select DS.
    if (E.SegmentPrefix == (Base >= 0 && RegIDs[Base] == BP ? 0x36u : 0x3eu))
      E.SegmentPrefix = 0;
    // Mod=00 r/m=110 encodes a direct address. Use 8 internally to
    // distinguish it from [bp], which requires a zero displacement.
    if (Base < 0)
      O.Code = Index < 0 ? 8 : (RegIDs[Index] == SI ? 4 : 5);
    else if (Index < 0)
      O.Code = RegIDs[Base] == BP ? 6 : 7;
    else
      O.Code = 2 * (RegIDs[Base] == BP) + (RegIDs[Index] == DI);
    return false;
  }
  bool operand(Operand &O, Encoding &E) {
    if (take("far"))
      O.Distance = Operand::Far;
    else if (take("near"))
      O.Distance = Operand::Near;
    else if (take("short"))
      O.Distance = Operand::Short;
    if (take("disp"))
      O.RawDisp = true;
    else if (take("byte"))
      O.Width = 8;
    else if (take("word"))
      O.Width = 16;
    int R = registerCode(token());
    if (R == -2)
      return Error(loc(), "invalid 8086 register");
    if (R >= 0) {
      Lex();
      if (R >= 16 && parseOptionalToken(AsmToken::Colon)) {
        if (E.SegmentPrefix || !getTok().is(AsmToken::LBrac))
          return Error(loc(), "invalid segment override");
        E.SegmentPrefix = 0x26 + 8 * (R - 16);
      } else {
        if (O.Width)
          return Error(loc(), "unexpected register size");
        O.Type = Operand::Reg;
        O.Code = R;
        return false;
      }
    }
    if (parseOptionalToken(AsmToken::LBrac))
      return memory(O, E);
    const MCExpr *Expr;
    if (getParser().parseExpression(Expr))
      return true;
    O.Type = Operand::Number;
    if (parseOptionalToken(AsmToken::Colon)) {
      O.Type = Operand::Pointer;
      O.Segment = value(Expr);
      if (getParser().parseExpression(Expr))
        return true;
    }
    O.Value = value(Expr);
    return false;
  }

public:
  I8086AsmParser(const MCSubtargetInfo &STI, MCAsmParser &Parser,
                 const MCInstrInfo &MII)
      : MCTargetAsmParser(STI, MII) {
    MCAsmParserExtension::Initialize(Parser);
    Parser.addAliasForDirective(".word", ".2byte");
  }
  void onBeginOfFile() override {
    getParser().getLexer().setLexNasmIntegers(true);
  }
  ParseStatus tryParseRegister(MCRegister &Reg, SMLoc &Start,
                               SMLoc &End) override {
    int Code = registerCode(token());
    if (Code < 0)
      return ParseStatus::NoMatch;
    Reg = RegIDs[Code];
    Start = loc();
    End = getTok().getEndLoc();
    Lex();
    return ParseStatus::Success;
  }
  bool parseRegister(MCRegister &Reg, SMLoc &Start, SMLoc &End) override {
    if (tryParseRegister(Reg, Start, End).isSuccess())
      return false;
    return Error(loc(), "expected register");
  }
  void convertToMapAndConstraints(unsigned, const OperandVector &) override {}
  bool parseInstruction(ParseInstructionInfo &, StringRef Name, SMLoc Loc,
                        OperandVector &) override {
    Encoding Initial;
    std::string Lower = Name.lower();
    while (true) {
      int R = registerCode(Lower);
      unsigned P = StringSwitch<unsigned>(Lower)
                       .Case("lock", 0xf0)
                       .Cases({"repne", "repnz"}, 0xf2)
                       .Cases({"rep", "repe", "repz"}, 0xf3)
                       .Default(0);
      if (R >= 16 && !Initial.SegmentPrefix)
        Initial.SegmentPrefix = 0x26 + 8 * (R - 16);
      else if (P && !Initial.GroupPrefix)
        Initial.GroupPrefix = P;
      else
        break;
      if (!getTok().is(AsmToken::Identifier))
        return Error(loc(), "expected instruction");
      Lower = token().lower();
      Lex();
    }
    StringRef N = canonical(Lower);
    bool Known = false, Operands = false, HasRelative = false;
    for (auto &F : forms())
      if (F.name() == N) {
        Known = true;
        Operands |= F.A != None;
        HasRelative |= F.relative();
      }
    if (!Known)
      return Error(Loc, "invalid instruction mnemonic");
    Operand A, B;
    if (!getTok().is(AsmToken::EndOfStatement)) {
      if (!Operands)
        return Error(loc(), "unexpected operand");
      if (operand(A, Initial))
        return true;
      if (parseOptionalToken(AsmToken::Comma) && operand(B, Initial))
        return true;
    }
    if (parseEOL())
      return true;
    if (N == "int" && !A.RawDisp && A.Type == Operand::Number &&
        A.Distance == Operand::Default && A.Width != 16 && A.is(3) &&
        B.Type == Operand::Empty) {
      N = "int3";
      A = Operand();
    }
    // A numeric destination is an offset in the linked segment. Keep it
    // relocatable until the linker knows the address of the next IP.
    if (A.Type == Operand::Number && HasRelative && !A.RawDisp &&
        A.Value.isImm()) {
      if (!fits(A.Value, 16))
        return Error(Loc, "branch destination out of range");
      A.Value = MCOperand::createExpr(
          MCConstantExpr::create(A.Value.getImm(), getContext()));
    }
    if (A.RawDisp && (A.Type != Operand::Number || !A.Value.isImm()))
      return Error(Loc, "expected constant displacement");
    bool Mem = A.Type == Operand::Memory || B.Type == Operand::Memory;
    bool Compare = N.starts_with("cmps") || N.starts_with("scas");
    bool String = Compare || N.starts_with("movs") || N.starts_with("lods") ||
                  N.starts_with("stos");
    if (Initial.GroupPrefix == 0xf0) {
      bool Lockable =
          StringSwitch<bool>(N)
              .Cases({"add", "adc", "sub", "sbb", "and", "or", "xor"}, true)
              .Cases({"inc", "dec", "neg", "not"}, true)
              .Default(false);
      if (!(N == "xchg" && Mem) && !(Lockable && A.Type == Operand::Memory))
        return Error(Loc, "invalid lock prefix");
    } else if (Initial.GroupPrefix &&
               (!String || (Initial.GroupPrefix == 0xf2 && !Compare)))
      return Error(Loc, "invalid repeat prefix");
    if (Initial.SegmentPrefix && !Mem && !String && N != "xlat")
      return Error(Loc, "invalid segment override");
    // The implicit count register does not determine the destination size.
    if (A.Type == Operand::Memory && !A.Width) {
      bool Shift =
          StringSwitch<bool>(N)
              .Cases({"shl", "shr", "sar", "rol", "ror", "rcl", "rcr"}, true)
              .Default(false);
      if (B.Type == Operand::Number && !Shift)
        A.Width = B.Width;
      if (!A.Width && (Shift || (B.Type != Operand::Reg && N != "push" &&
                                 N != "pop" && N != "call" && N != "jmp")))
        return Error(Loc, "ambiguous memory size");
    }
    const Form *Best = nullptr;
    Encoding Choice;
    for (auto &F : forms()) {
      if (F.name() != N)
        continue;
      if ((F.ID == MOVrs || F.ID == POPs) && A.Type == Operand::Reg &&
          RegIDs[A.Code] == CS)
        continue;
      if ((A.Distance != Operand::Default && !F.relative() && N != "jmp" &&
           N != "call") ||
          B.Distance != Operand::Default)
        continue;
      auto attempt = [&](const Operand &L, const Operand &R) {
        Encoding E = Initial;
        if (F.Ext < 8)
          E.ModRMByte = F.Ext << 3;
        if (!match(F.A, L, E) || !match(F.B, R, E))
          return;
        // Compare the entire instruction first, then the actual opcode byte.
        if (!Best ||
            std::pair(E.size(F), F.Byte | E.Bits) <
                std::pair(Choice.size(*Best), Best->Byte | Choice.Bits)) {
          Best = &F;
          Choice = E;
        }
      };
      attempt(A, B);
      if (N == "xchg" || (N == "test" && B.Type == Operand::Memory))
        attempt(B, A);
    }
    if (!Best)
      return Error(Loc, "invalid operand for instruction");
    Pending.clear();
    Choice.build(Pending, Best->ID);
    return false;
  }
  bool matchAndEmitInstruction(SMLoc Loc, unsigned &Opcode, OperandVector &,
                               MCStreamer &Out, uint64_t &, bool) override {
    Opcode = Pending.getOpcode();
    Pending.setLoc(Loc);
    Out.emitInstruction(Pending, getSTI());
    return false;
  }
};
} // namespace
extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeI8086AsmParser() {
  RegisterMCAsmParser<I8086AsmParser> X(getTheI8086Target());
}
