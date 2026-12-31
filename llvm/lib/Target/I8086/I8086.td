//===-- I8086.td - Intel 8086 target ---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

def : Processor<"generic", NoItineraries, []>;
def : Processor<"8086", NoItineraries, []>;

class GPR16<string Name, bits<3> Enc> : Register<Name> {
  let Namespace = "I8086";
  let HWEncoding{2-0} = Enc;
}

def AX : GPR16<"ax", 0>;
def CX : GPR16<"cx", 1>;
def DX : GPR16<"dx", 2>;
def BX : GPR16<"bx", 3>;
def SP : GPR16<"sp", 4>;
def BP : GPR16<"bp", 5>;
def SI : GPR16<"si", 6>;
def DI : GPR16<"di", 7>;

def GR16 : RegisterClass<"I8086", [i16], 16,
                         (add AX, CX, DX, BX, SI, DI, BP, SP)>;
defm : RemapAllTargetPseudoPointerOperands<GR16>;

class FixedOp<bits<8> Opcode, string Name> : Instruction {
  let Namespace = "I8086";
  let OutOperandList = (outs);
  let InOperandList = (ins);
  let AsmString = Name;
  let Size = 1;
  let TSFlags{7-0} = Opcode;
}

let mayLoad = 0, mayStore = 0, hasSideEffects = 0 in
def NOP : FixedOp<0x90, "nop">;

def I8086InstrInfo : InstrInfo;
def I8086 : Target {
  let InstructionSet = I8086InstrInfo;
}
