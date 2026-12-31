//===-- I8086Codec.h - Intel 8086 MC support ----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_I8086_MCTARGETDESC_I8086CODEC_H
#define LLVM_LIB_TARGET_I8086_MCTARGETDESC_I8086CODEC_H
#include "I8086MCTargetDesc.h"
#include "llvm/ADT/StringTable.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInst.h"

namespace llvm {
class Target;
}
namespace llvm::I8086 {
void registerBackend(Target &T);
enum Kind {
  None,
  R8,
  R16,
  RM8,
  RM16,
  Op8,
  Op16,
  OpSeg,
  Seg,
  Acc8,
  Acc16,
  Addr8,
  Addr16,
  Mem,
  FarMem,
  AnyRM,
  One,
  Count,
  Port,
  Escape,
  I8,
  I16,
  Signed8,
  Rel8,
  Rel16,
  FarPtr,
  Ten
};
struct Form {
  unsigned ID;
  StringTable::Offset Name;
  unsigned Byte;
  Kind A, B;
  unsigned Ext;
  StringRef name() const;
  bool hasRM() const;
  unsigned immSize() const;
  bool relative() const { return A == Rel8 || A == Rel16; }
  unsigned mask() const;
};
ArrayRef<Form> forms();
#define GET_Forms_DECL
#include "I8086GenForms.inc"

/// Return the register bank index, -1 for a symbol or -2 for a later CPU
/// register.
int registerCode(StringRef Text);
inline constexpr StringLiteral Registers[] = {
    "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh", "ax", "cx",
    "dx", "bx", "sp", "bp", "si", "di", "es", "cs", "ss", "ds"};
inline constexpr StringLiteral Addresses[] = {
    "bx+si", "bx+di", "bp+si", "bp+di", "si", "di", "bp", "bx"};

// Preserve the chosen form and addressing mode through MC streaming. Only
// displacement, immediate and far segment can contain symbolic expressions.
enum Field {
  Prefix,
  Override,
  OpBits,
  ModRM,
  Disp,
  Imm,
  FarSegment,
  ForceShort
};
struct Encoding {
  unsigned GroupPrefix = 0, SegmentPrefix = 0, Bits = 0, ModRMByte = 0;
  MCOperand Displacement = MCOperand::createImm(0), Immediate = Displacement,
            Segment = Displacement;
  bool Short = false;
  void build(MCInst &MI, unsigned ID) const;
  unsigned size(const Form &F) const;
};
unsigned dispSize(const Form &F, unsigned ModRMByte);
void print(const MCInst &MI, raw_ostream &OS, const MCAsmInfo &MAI);
} // namespace llvm::I8086
#endif
