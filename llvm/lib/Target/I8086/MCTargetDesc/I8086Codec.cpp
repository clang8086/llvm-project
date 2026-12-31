//===-- I8086Codec.cpp - Intel 8086 MC support ----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Codec.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/Support/raw_ostream.h"

namespace llvm::I8086 {
#define GET_Forms_IMPL
#include "I8086GenForms.inc"
// Do not reinterpret a newer CPU register as an unresolved symbol.
int registerCode(StringRef Text) {
  if (StringSwitch<bool>(Text.lower())
          .Cases({"fs", "gs", "spl", "bpl", "sil", "dil"}, true)
          .Cases({"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"}, true)
          .Cases({"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi"}, true)
          .Default(false))
    return -2;
  for (unsigned J = 0; J < std::size(Registers); ++J)
    if (Text.equals_insensitive(Registers[J]))
      return J;
  return -1;
}

ArrayRef<Form> forms() { return Forms; }
StringRef Form::name() const { return getFormStr(Name); }
static bool isRM(Kind K) {
  return K == RM8 || K == RM16 || K == Mem || K == FarMem || K == AnyRM;
}
bool Form::hasRM() const { return isRM(A) || isRM(B); }
unsigned Form::mask() const {
  if (A == OpSeg)
    return 0xe7;
  if (A == Op8 || A == Op16 || B == Op16 || A == Escape)
    return 0xf8;
  return 0xff;
}
unsigned Form::immSize() const {
  if (A == I16 || B == I16 || A == Rel16 || A == FarPtr)
    return 2;
  return A == I8 || B == I8 || A == Rel8 || B == Signed8 || A == Ten;
}
unsigned dispSize(const Form &F, unsigned MR) {
  if (!F.hasRM())
    return F.A == Addr8 || F.A == Addr16 || F.B == Addr8 || F.B == Addr16 ? 2
                                                                          : 0;
  unsigned Mod = MR >> 6;
  if (!Mod)
    return (MR & 7) == 6 ? 2 : 0;
  return Mod == 3 ? 0 : Mod;
}
unsigned Encoding::size(const Form &F) const {
  return !!GroupPrefix + !!SegmentPrefix + 1 + F.hasRM() +
         dispSize(F, ModRMByte) + F.immSize() + 2 * (F.A == FarPtr);
}
void Encoding::build(MCInst &MI, unsigned ID) const {
  MI.setOpcode(ID);
  for (unsigned V : {GroupPrefix, SegmentPrefix, Bits, ModRMByte})
    MI.addOperand(MCOperand::createImm(V));
  for (auto V : {Displacement, Immediate, Segment, MCOperand::createImm(Short)})
    MI.addOperand(V);
}
void print(const MCInst &MI, raw_ostream &OS, const MCAsmInfo &MAI) {
  const Form &F = *lookupForm(MI.getOpcode());
  auto val = [&](unsigned N) { return unsigned(MI.getOperand(N).getImm()); };
  auto num = [&](unsigned N) {
    auto &O = MI.getOperand(N);
    if (O.isExpr())
      MAI.printExpr(OS, *O.getExpr());
    else
      OS << O.getImm();
  };
  unsigned MR = val(ModRM), R = (MR >> 3) & 7, S = val(Override),
           Bits = val(OpBits);
  OS << '\t';
  if (unsigned P = val(Prefix))
    OS << (P == 0xf0 ? "lock " : P == 0xf2 ? "repne " : "rep ");
  if (S && !F.hasRM() && !dispSize(F, MR))
    OS << Registers[16 + ((S >> 3) & 3)] << ' ';
  OS << F.name();
  auto operand = [&](Kind K) {
    switch (K) {
    case None:
    case Ten:
      return;
    case Acc8:
      OS << "al";
      return;
    case Acc16:
      OS << "ax";
      return;
    case Port:
      OS << "dx";
      return;
    case Count:
      OS << "cl";
      return;
    case One:
      OS << 1;
      return;
    case Escape:
      OS << (Bits * 8 + R);
      return;
    case OpSeg:
      OS << Registers[16 + (Bits >> 3)];
      return;
    case Seg:
      OS << Registers[16 + R];
      return;
    case R8:
    case R16:
      OS << Registers[R + 8 * (K == R16)];
      return;
    case Op8:
    case Op16:
      OS << Registers[Bits + 8 * (K == Op16)];
      return;
    case FarPtr:
      num(FarSegment);
      OS << ':';
      num(Imm);
      return;
    case Rel8:
    case Rel16:
      if (val(ForceShort))
        OS << "short ";
      else if (F.ID == JMP)
        OS << "near ";
      if (MI.getOperand(Imm).isImm())
        OS << "disp ";
      num(Imm);
      return;
    case I8:
    case I16:
    case Signed8:
      num(Imm);
      return;
    default:
      break;
    }
    if (MR >= 192) {
      OS << Registers[(MR & 7) + 8 * (K != RM8)];
      return;
    }
    if (K == FarMem)
      OS << "far ";
    if ((K == RM8 || K == RM16) && F.A == K && F.B != R8 && F.B != R16)
      OS << (K == RM8 ? "byte " : "word ");
    OS << '[';
    if (S)
      OS << Registers[16 + ((S >> 3) & 3)] << ':';
    if (!F.hasRM() || (MR & 0xc7) == 6)
      num(Disp);
    else {
      OS << Addresses[MR & 7];
      auto &D = MI.getOperand(Disp);
      if (D.isExpr() || D.getImm()) {
        if (D.isExpr() || D.getImm() > 0)
          OS << '+';
        num(Disp);
      }
    }
    OS << ']';
  };
  if (F.A != None && F.A != Ten) {
    OS << '\t';
    operand(F.A);
  }
  if (F.B != None) {
    OS << ", ";
    operand(F.B);
  }
}
} // namespace llvm::I8086
