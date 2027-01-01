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

class Reg<string Name, bits<3> Enc> : Register<Name> {
  let Namespace = "I8086";
  let HWEncoding{2-0} = Enc;
}

def AL : Reg<"al", 0>;
def CL : Reg<"cl", 1>;
def DL : Reg<"dl", 2>;
def BL : Reg<"bl", 3>;
def AH : Reg<"ah", 4>;
def CH : Reg<"ch", 5>;
def DH : Reg<"dh", 6>;
def BH : Reg<"bh", 7>;

let Namespace = "I8086" in {
  def sub_lo : SubRegIndex<8, 0>;
  def sub_hi : SubRegIndex<8, 8>;
}
class Pair<string Name, bits<3> Enc, Register Lo, Register Hi> : Reg<Name, Enc> {
  let SubRegs = [Lo, Hi];
  let SubRegIndices = [sub_lo, sub_hi];
  let CoveredBySubRegs = 1;
}

def AX : Pair<"ax", 0, AL, AH>;
def CX : Pair<"cx", 1, CL, CH>;
def DX : Pair<"dx", 2, DL, DH>;
def BX : Pair<"bx", 3, BL, BH>;
def SP : Reg<"sp", 4>;
def BP : Reg<"bp", 5>;
def SI : Reg<"si", 6>;
def DI : Reg<"di", 7>;

// CF is independent of the other arithmetic flags: INC and DEC preserve it.
def CF : Register<"cf"> { let Namespace = "I8086"; }
def FLAGS : Register<"flags"> { let Namespace = "I8086"; }

def ES : Reg<"es", 0>;
def CS : Reg<"cs", 1>;
def SS : Reg<"ss", 2>;
def DS : Reg<"ds", 3>;

// Allow inline asm to name both parts of the condition code state.
def CCR : RegisterClass<"I8086", [i16], 16, (add FLAGS, CF)> {
  let isAllocatable = 0;
  let CopyCost = -1;
}
def SR : RegisterClass<"I8086", [i16], 16, (add ES, CS, SS, DS)>;
def GR8 : RegisterClass<"I8086", [i8], 8,
                        (add AL, DL, BL, CL, AH, DH, BH, CH)>;
def GR16 : RegisterClass<"I8086", [i16], 16,
                         (add AX, DX, BX, SI, DI, CX, BP, SP)>;
// Single-register DS addresses. BP uses SS and SP is not addressable.
def AddrRegs : RegisterClass<"I8086", [i16], 16, (add BX, SI, DI)>;
defm : RemapAllTargetPseudoPointerOperands<GR16>;

include "llvm/TableGen/SearchableTable.td"

// One MC opcode per encoding. The two operand kinds describe both the
// assembly syntax and where the operands live in the instruction.
class Form<string mnemonic, int op, string lhs = "None", string rhs = "None",
           int ext = 8> : Instruction {
  let Namespace = "I8086";
  let OutOperandList = (outs);
  let InOperandList = (ins variable_ops);
  let AsmString = mnemonic;
  Instruction ID = !cast<Instruction>(NAME);
  bits<8> Byte = op;
  string LHS = lhs;
  string RHS = rhs;
  bits<8> Extension = ext;
}

def Forms : GenericTable {
  let FilterClass = "Form";
  let Fields = ["ID", "AsmString", "Byte", "LHS", "RHS", "Extension"];
  string TypeOf_LHS = "code";
  string TypeOf_RHS = "code";
  let PrimaryKey = ["ID"];
  let PrimaryKeyName = "lookupForm";
}

multiclass ALUForms<string n, int g> {
  def mr8  : Form<n, !add(!mul(g, 8), 2), "R8", "RM8">;
  def mr16 : Form<n, !add(!mul(g, 8), 3), "R16", "RM16">;
  def ai8  : Form<n, !add(!mul(g, 8), 4), "Acc8", "I8">;
  def ai16 : Form<n, !add(!mul(g, 8), 5), "Acc16", "I16">;
}

// Register forms of the two-address ALU instructions. The MC operand
// containing the destination also supplies the first input.
class TwoAddr<string n, int op, string lhs, string rhs, int ext, RegisterClass rc>
    : Form<n, op, lhs, rhs, ext> {
  let OutOperandList = (outs rc:$dst);
  let Constraints = "$src = $dst";
  let Defs = [FLAGS, CF];
}

class ALUOp<string n, int op, string lhs, string rhs, int ext,
            RegisterClass rc, DAGOperand operand, dag operation>
    : TwoAddr<n, op, lhs, rhs, ext, rc> {
  let InOperandList = (ins rc:$src, operand:$rhs);
  let Pattern = [(set rc:$dst, operation)];
}

def sext8imm : ImmLeaf<i16, [{ return isInt<8>(Imm); }]>;

multiclass ALU<string n, int g, SDPatternOperator node> : ALUForms<n, g> {
  def rm8  : ALUOp<n, !mul(g, 8), "RM8", "R8", 8, GR8, GR8,
                   (node GR8:$src, GR8:$rhs)>;
  def rm16 : ALUOp<n, !add(!mul(g, 8), 1), "RM16", "R16", 8, GR16, GR16,
                   (node GR16:$src, GR16:$rhs)>;
  def mi8  : ALUOp<n, 0x80, "RM8", "I8", g, GR8, i8imm,
                   (node GR8:$src, imm:$rhs)>;
  def mi16 : ALUOp<n, 0x81, "RM16", "I16", g, GR16, i16imm,
                   (node GR16:$src, imm:$rhs)>;
  def mis  : ALUOp<n, 0x83, "RM16", "Signed8", g, GR16, i16imm,
                   (node GR16:$src, sext8imm:$rhs)>;
}
defm ADD : ALU<"add", 0, add>;
defm OR  : ALU<"or", 1, or>;
let Uses = [CF] in {
  defm ADC : ALU<"adc", 2, adde>;
  defm SBB : ALU<"sbb", 3, sube>;
}
defm AND : ALU<"and", 4, and>;
defm SUB : ALU<"sub", 5, sub>;
defm XOR : ALU<"xor", 6, xor>;
// The type legalizer uses the glued variants for multiword arithmetic.
def : Pat<(addc GR16:$a, GR16:$b), (ADDrm16 GR16:$a, GR16:$b)>;
def : Pat<(subc GR16:$a, GR16:$b), (SUBrm16 GR16:$a, GR16:$b)>;

def I8086cmp : SDNode<"I8086ISD::CMP", SDTypeProfile<0, 2, [SDTCisSameAs<0, 1>]>,
                      [SDNPOutGlue]>;
def I8086test : SDNode<"I8086ISD::TEST", SDTypeProfile<0, 2, [SDTCisSameAs<0, 1>]>,
                       [SDNPOutGlue, SDNPCommutative]>;

class Compare<string n, int op, string lhs, string rhs, int ext,
              RegisterClass rc, DAGOperand operand, dag operation>
    : Form<n, op, lhs, rhs, ext> {
  let InOperandList = (ins rc:$src, operand:$rhs);
  let Defs = [FLAGS, CF];
  let Pattern = [operation];
}
defm CMP : ALUForms<"cmp", 7>;
def CMPrm8 : Compare<"cmp", 0x38, "RM8", "R8", 8, GR8, GR8,
                     (I8086cmp GR8:$src, GR8:$rhs)>;
def CMPrm16 : Compare<"cmp", 0x39, "RM16", "R16", 8, GR16, GR16,
                      (I8086cmp GR16:$src, GR16:$rhs)>;
def CMPmi8 : Compare<"cmp", 0x80, "RM8", "I8", 7, GR8, i8imm,
                     (I8086cmp GR8:$src, imm:$rhs)>;
def CMPmi16 : Compare<"cmp", 0x81, "RM16", "I16", 7, GR16, i16imm,
                      (I8086cmp GR16:$src, imm:$rhs)>;
def CMPmis : Compare<"cmp", 0x83, "RM16", "Signed8", 7, GR16, i16imm,
                     (I8086cmp GR16:$src, sext8imm:$rhs)>;

class Load<int op, string lhs, string rhs, RegisterClass rc>
    : Form<"mov", op, lhs, rhs> {
  let OutOperandList = (outs rc:$dst);
  let InOperandList = (ins AddrRegs:$addr);
  let Pattern = [(set rc:$dst, (load AddrRegs:$addr))];
}
class Store<int op, string lhs, string rhs, RegisterClass rc>
    : Form<"mov", op, lhs, rhs> {
  let InOperandList = (ins AddrRegs:$addr, rc:$src);
  let Pattern = [(store rc:$src, AddrRegs:$addr)];
}
def MOVmr8 : Load<0x8a, "R8", "RM8", GR8>;
def MOVmr16 : Load<0x8b, "R16", "RM16", GR16>;
def MOVrm8 : Store<0x88, "RM8", "R8", GR8>;
def MOVrm16 : Store<0x89, "RM16", "R16", GR16>;
// Register copies use the register-direct encodings of MOVrm8 and MOVrm16.
class MoveReg<RegisterClass rc> : Instruction {
  let Namespace = "I8086";
  let OutOperandList = (outs rc:$dst);
  let InOperandList = (ins rc:$src);
  let isPseudo = 1;
  let isCodeGenOnly = 1;
  let isMoveReg = 1;
}
def MOVrr8 : MoveReg<GR8>;
def MOVrr16 : MoveReg<GR16>;
// Frame index elimination selects BP or the aligned DI base and replaces
// the slot with a signed displacement.
class SpillOp<dag outs, dag ins> : Instruction {
  let Namespace = "I8086";
  let OutOperandList = outs;
  let InOperandList = ins;
  let Uses = [BP];
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}
let mayLoad = 1 in {
  def Reload8 : SpillOp<(outs GR8:$dst), (ins i16imm:$offset)>;
  def Reload16 : SpillOp<(outs GR16:$dst), (ins i16imm:$offset)>;
}
let mayStore = 1 in {
  def Spill8 : SpillOp<(outs), (ins i16imm:$offset, GR8:$src)>;
  def Spill16 : SpillOp<(outs), (ins i16imm:$offset, GR16:$src)>;
}

// A frame index is already relative to BP, even when SP changes for a call.
def stackslot : ComplexPattern<iPTR, 1, "selectStackSlot", [frameindex]>;
def : Pat<(i8 (load stackslot:$slot)), (Reload8 stackslot:$slot)>;
def : Pat<(i16 (load stackslot:$slot)), (Reload16 stackslot:$slot)>;
def : Pat<(store GR8:$src, stackslot:$slot), (Spill8 stackslot:$slot, GR8:$src)>;
def : Pat<(store GR16:$src, stackslot:$slot), (Spill16 stackslot:$slot, GR16:$src)>;

def MOVsr : Form<"mov", 0x8c, "RM16", "Seg">;
def MOVrs : Form<"mov", 0x8e, "Seg", "RM16">;
def MOVam8 : Form<"mov", 0xa0, "Acc8", "Addr8">;
def MOVam16 : Form<"mov", 0xa1, "Acc16", "Addr16">;
def MOVma8 : Form<"mov", 0xa2, "Addr8", "Acc8">;
def MOVma16 : Form<"mov", 0xa3, "Addr16", "Acc16">;
class MoveImm<int op, string lhs, string rhs, RegisterClass rc, Operand immTy>
    : Form<"mov", op, lhs, rhs> {
  let OutOperandList = (outs rc:$dst);
  let InOperandList = (ins immTy:$imm);
  let Pattern = [(set rc:$dst, imm:$imm)];
  let isMoveImm = 1;
  let isReMaterializable = 1;
}
def MOVri8 : MoveImm<0xb0, "Op8", "I8", GR8, i8imm>;
def MOVri16 : MoveImm<0xb8, "Op16", "I16", GR16, i16imm>;
def MOVmi8 : Form<"mov", 0xc6, "RM8", "I8", 0>;
def MOVmi16 : Form<"mov", 0xc7, "RM16", "I16", 0>;
def TEST8 : Compare<"test", 0x84, "RM8", "R8", 8, GR8, GR8,
                    (I8086test GR8:$src, GR8:$rhs)>;
def TEST16 : Compare<"test", 0x85, "RM16", "R16", 8, GR16, GR16,
                     (I8086test GR16:$src, GR16:$rhs)>;
def TESTai8 : Form<"test", 0xa8, "Acc8", "I8">;
def TESTai16 : Form<"test", 0xa9, "Acc16", "I16">;
def TESTmi8 : Compare<"test", 0xf6, "RM8", "I8", 0, GR8, i8imm,
                      (I8086test GR8:$src, imm:$rhs)>;
def TESTmi16 : Compare<"test", 0xf7, "RM16", "I16", 0, GR16, i16imm,
                       (I8086test GR16:$src, imm:$rhs)>;
def XCHG8 : Form<"xchg", 0x86, "RM8", "R8">;
def XCHG16 : Form<"xchg", 0x87, "RM16", "R16">;
def XCHGa : Form<"xchg", 0x90, "Acc16", "Op16">;
def LEA : Form<"lea", 0x8d, "R16", "Mem"> {
  let OutOperandList = (outs GR16:$dst);
  let InOperandList = (ins i16imm:$offset);
  let Uses = [BP];
}
def LES : Form<"les", 0xc4, "R16", "Mem">;
def LDS : Form<"lds", 0xc5, "R16", "Mem">;

class IncDec<string n, int op, string lhs, int ext, RegisterClass rc, dag operation>
    : TwoAddr<n, op, lhs, "None", ext, rc> {
  let InOperandList = (ins rc:$src);
  let Defs = [FLAGS];
  let Pattern = [(set rc:$dst, operation)];
}
def INC : IncDec<"inc", 0x40, "Op16", 8, GR16, (add GR16:$src, 1)>;
def DEC : IncDec<"dec", 0x48, "Op16", 8, GR16, (add GR16:$src, -1)>;
def I8086push : SDNode<"I8086ISD::PUSH", SDTypeProfile<0, 1, [SDTCisVT<0, i16>]>,
                       [SDNPHasChain, SDNPMayStore]>;
let Uses = [SP], Defs = [SP] in {
  def PUSH : Form<"push", 0x50, "Op16"> {
    let InOperandList = (ins GR16:$src);
    let mayStore = 1;
    let Pattern = [(I8086push GR16:$src)];
  }
  def POP : Form<"pop", 0x58, "Op16"> {
    let OutOperandList = (outs GR16:$dst);
    let InOperandList = (ins);
    let mayLoad = 1;
  }
}
def PUSHs : Form<"push", 0x06, "OpSeg">;
def POPs : Form<"pop", 0x07, "OpSeg">;
def PUSHm : Form<"push", 0xff, "RM16", "None", 6>;
def POPm : Form<"pop", 0x8f, "RM16", "None", 0>;
def INCb : IncDec<"inc", 0xfe, "RM8", 0, GR8, (add GR8:$src, 1)>;
def DECb : IncDec<"dec", 0xfe, "RM8", 1, GR8, (add GR8:$src, -1)>;
def INCw : Form<"inc", 0xff, "RM16", "None", 0>;
def DECw : Form<"dec", 0xff, "RM16", "None", 1>;
class UnaryOp<string n, int op, string lhs, int ext, RegisterClass rc,
              SDPatternOperator node>
    : TwoAddr<n, op, lhs, "None", ext, rc> {
  let InOperandList = (ins rc:$src);
  let Pattern = [(set rc:$dst, (node rc:$src))];
}
let Defs = []<Register> in {
  def NOTb : UnaryOp<"not", 0xf6, "RM8", 2, GR8, not>;
  def NOTw : UnaryOp<"not", 0xf7, "RM16", 2, GR16, not>;
}
def NEGb : UnaryOp<"neg", 0xf6, "RM8", 3, GR8, ineg>;
def NEGw : UnaryOp<"neg", 0xf7, "RM16", 3, GR16, ineg>;
// Multiply consumes the low half. Divide consumes the whole pair.
// Both produce a pair, with the quotient in the low half for division.
multiclass MulDiv<string n, int g, bit divide> {
  def b : Form<n, 0xf6, "RM8", "None", g> {
    let InOperandList = (ins GR8:$src);
    let Uses = !if(divide, [AX], [AL]);
    let Defs = [AL, AH, FLAGS, CF];
  }
  def w : Form<n, 0xf7, "RM16", "None", g> {
    let InOperandList = (ins GR16:$src);
    let Uses = !if(divide, [AX, DX], [AX]);
    let Defs = [AX, DX, FLAGS, CF];
  }
}
defm MUL : MulDiv<"mul", 4, 0>;
defm IMUL : MulDiv<"imul", 5, 0>;
defm DIV : MulDiv<"div", 6, 1>;
defm IDIV : MulDiv<"idiv", 7, 1>;

multiclass ShiftThroughCarry<string n, int g> {
  let Defs = [FLAGS, CF] in {
    let Uses = [CF] in {
      def b1 : Form<n, 0xd0, "RM8", "One", g>;
      def w1 : Form<n, 0xd1, "RM16", "One", g>;
    }
    let Uses = [CF, CL] in {
      def bc : Form<n, 0xd2, "RM8", "Count", g>;
      def wc : Form<n, 0xd3, "RM16", "Count", g>;
    }
  }
}
class ShiftOp<string n, int op, string lhs, int ext, RegisterClass rc,
              SDPatternOperator node, bit one>
    : TwoAddr<n, op, lhs, !if(one, "One", "Count"), ext, rc> {
  let InOperandList = (ins rc:$src);
  let Uses = !if(one, []<Register>, [CL]);
  let Pattern = !if(one, [(set rc:$dst, (node rc:$src, (i8 1)))],
                         [(set rc:$dst, (node rc:$src, CL))]);
}
multiclass ShiftALU<string n, int g, SDPatternOperator node> {
  def b1 : ShiftOp<n, 0xd0, "RM8", g, GR8, node, 1>;
  def w1 : ShiftOp<n, 0xd1, "RM16", g, GR16, node, 1>;
  def bc : ShiftOp<n, 0xd2, "RM8", g, GR8, node, 0>;
  def wc : ShiftOp<n, 0xd3, "RM16", g, GR16, node, 0>;
}
defm ROL : ShiftALU<"rol", 0, rotl>;
defm ROR : ShiftALU<"ror", 1, rotr>;
defm RCL : ShiftThroughCarry<"rcl", 2>;
defm RCR : ShiftThroughCarry<"rcr", 3>;
defm SHL : ShiftALU<"shl", 4, shl>;
defm SHR : ShiftALU<"shr", 5, srl>;
defm SAR : ShiftALU<"sar", 7, sra>;
def ESC : Form<"esc", 0xd8, "Escape", "AnyRM">;

def IN8 : Form<"in", 0xe4, "Acc8", "I8">;
def IN16 : Form<"in", 0xe5, "Acc16", "I8">;
def OUT8 : Form<"out", 0xe6, "I8", "Acc8">;
def OUT16 : Form<"out", 0xe7, "I8", "Acc16">;
def INdx8 : Form<"in", 0xec, "Acc8", "Port">;
def INdx16 : Form<"in", 0xed, "Acc16", "Port">;
def OUTdx8 : Form<"out", 0xee, "Port", "Acc8">;
def OUTdx16 : Form<"out", 0xef, "Port", "Acc16">;

def I8086call : SDNode<"I8086ISD::CALL", SDTypeProfile<0, -1, [SDTCisPtrTy<0>]>,
                       [SDNPHasChain, SDNPOutGlue, SDNPVariadic]>;
let isCall = 1, Uses = [SP], Defs = [FLAGS] in {
  def CALL : Form<"call", 0xe8, "Rel16"> {
    let InOperandList = (ins i16imm:$callee);
  }
  def CALLm : Form<"call", 0xff, "RM16", "None", 2> {
    let InOperandList = (ins GR16:$callee);
    let Pattern = [(I8086call GR16:$callee)];
  }
}
def : Pat<(I8086call tglobaladdr:$callee), (CALL tglobaladdr:$callee)>;
def : Pat<(I8086call texternalsym:$callee), (CALL texternalsym:$callee)>;
def brtarget : Operand<OtherVT>;
let isBranch = 1, isTerminator = 1, isBarrier = 1 in {
  def JMP : Form<"jmp", 0xe9, "Rel16"> {
    let InOperandList = (ins brtarget:$target);
    let Pattern = [(br bb:$target)];
  }
  def JMPm : Form<"jmp", 0xff, "RM16", "None", 4> {
    let InOperandList = (ins GR16:$target);
    let Pattern = [(brind GR16:$target)];
    let isIndirectBranch = 1;
  }
}
def JMPs : Form<"jmp", 0xeb, "Rel8">;
def CALLf : Form<"call", 0x9a, "FarPtr">;
def JMPf : Form<"jmp", 0xea, "FarPtr">;
def CALLfm : Form<"call", 0xff, "FarMem", "None", 3>;
def JMPfm : Form<"jmp", 0xff, "FarMem", "None", 5>;
def RETi : Form<"ret", 0xc2, "I16">;
def RETFi : Form<"retf", 0xca, "I16">;
def INT : Form<"int", 0xcd, "I8">;
def AAM : Form<"aam", 0xd4, "Ten">;
def AAD : Form<"aad", 0xd5, "Ten">;
class CondBranch<string n, int op, list<Register> flags>
    : Form<n, op, "Rel8"> {
  let InOperandList = (ins brtarget:$target);
  let isBranch = 1;
  let isTerminator = 1;
  let Uses = flags;
}
def JO  : CondBranch<"jo",  0x70, [FLAGS]>;
def JNO : CondBranch<"jno", 0x71, [FLAGS]>;
def JB  : CondBranch<"jb",  0x72, [CF]>;
def JAE : CondBranch<"jae", 0x73, [CF]>;
def JE  : CondBranch<"je",  0x74, [FLAGS]>;
def JNE : CondBranch<"jne", 0x75, [FLAGS]>;
def JBE : CondBranch<"jbe", 0x76, [CF, FLAGS]>;
def JA  : CondBranch<"ja",  0x77, [CF, FLAGS]>;
def JS  : CondBranch<"js",  0x78, [FLAGS]>;
def JNS : CondBranch<"jns", 0x79, [FLAGS]>;
def JP  : CondBranch<"jp",  0x7a, [FLAGS]>;
def JNP : CondBranch<"jnp", 0x7b, [FLAGS]>;
def JL  : CondBranch<"jl",  0x7c, [FLAGS]>;
def JGE : CondBranch<"jge", 0x7d, [FLAGS]>;
def JLE : CondBranch<"jle", 0x7e, [FLAGS]>;
def JG  : CondBranch<"jg",  0x7f, [FLAGS]>;

def I8086select : SDNode<"I8086ISD::SELECT_CC",
    SDTypeProfile<1, 3, [SDTCisSameAs<0, 1>, SDTCisSameAs<0, 2>, SDTCisVT<3, i16>]>,
    [SDNPInGlue]>;
class SelectOp<RegisterClass rc> : Instruction {
  let Namespace = "I8086";
  let OutOperandList = (outs rc:$dst);
  let InOperandList = (ins rc:$true, rc:$false, i16imm:$cc);
  let Pattern = [(set rc:$dst, (I8086select rc:$true, rc:$false, timm:$cc))];
  let Uses = [FLAGS, CF];
  let usesCustomInserter = 1;
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}
def Select8 : SelectOp<GR8>;
def Select16 : SelectOp<GR16>;

def LOOPNE : Form<"loopne", 0xe0, "Rel8">;
def LOOPE : Form<"loope", 0xe1, "Rel8">;
def LOOP : Form<"loop", 0xe2, "Rel8">;
def JCXZ : Form<"jcxz", 0xe3, "Rel8">;
def DAA : Form<"daa", 0x27>;
def DAS : Form<"das", 0x2f>;
def AAA : Form<"aaa", 0x37>;
def AAS : Form<"aas", 0x3f>;
def NOP : Form<"nop", 0x90>;
def CBW : Form<"cbw", 0x98> {
  let InOperandList = (ins);
  let Uses = [AL];
  let Defs = [AX];
  let Pattern = [(set AX, (sext AL))];
}
def CWD : Form<"cwd", 0x99> {
  let InOperandList = (ins);
  let Uses = [AX];
  let Defs = [DX];
}
def WAIT : Form<"wait", 0x9b>;
def PUSHF : Form<"pushf", 0x9c>;
def POPF : Form<"popf", 0x9d>;
def SAHF : Form<"sahf", 0x9e>;
def LAHF : Form<"lahf", 0x9f>;
def MOVSB : Form<"movsb", 0xa4>;
def MOVSW : Form<"movsw", 0xa5>;
def CMPSB : Form<"cmpsb", 0xa6>;
def CMPSW : Form<"cmpsw", 0xa7>;
def STOSB : Form<"stosb", 0xaa>;
def STOSW : Form<"stosw", 0xab>;
def LODSB : Form<"lodsb", 0xac>;
def LODSW : Form<"lodsw", 0xad>;
def SCASB : Form<"scasb", 0xae>;
def SCASW : Form<"scasw", 0xaf>;
def I8086callseq_start : SDNode<"ISD::CALLSEQ_START",
    SDCallSeqStart<[SDTCisVT<0, i16>, SDTCisVT<1, i16>]>,
    [SDNPHasChain, SDNPOutGlue]>;
def I8086callseq_end : SDNode<"ISD::CALLSEQ_END",
    SDCallSeqEnd<[SDTCisVT<0, i16>, SDTCisVT<1, i16>]>,
    [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue]>;

class CallFrame<dag pattern> : Instruction {
  let Namespace = "I8086";
  let OutOperandList = (outs);
  let InOperandList = (ins i16imm:$size, i16imm:$extra);
  let Pattern = [pattern];
  let Uses = [SP];
  let Defs = [SP, FLAGS, CF];
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}
def ADJCALLSTACKDOWN : CallFrame<(I8086callseq_start timm:$size, timm:$extra)>;
def ADJCALLSTACKUP : CallFrame<(I8086callseq_end timm:$size, timm:$extra)>;

def I8086ret : SDNode<"I8086ISD::RET_GLUE", SDTNone,
                      [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;
def RET : Form<"ret", 0xc3> {
  let InOperandList = (ins);
  let Pattern = [(I8086ret)];
  let isReturn = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}
def RETF : Form<"retf", 0xcb>;
def INT3 : Form<"int3", 0xcc>;
def INTO : Form<"into", 0xce>;
def IRET : Form<"iret", 0xcf>;
def SALC : Form<"salc", 0xd6>;
def XLAT : Form<"xlat", 0xd7>;
def HLT : Form<"hlt", 0xf4>;
let Defs = [CF] in {
  def CMC : Form<"cmc", 0xf5> { let Uses = [CF]; }
  def CLC : Form<"clc", 0xf8>;
  def STC : Form<"stc", 0xf9>;
}
def CLI : Form<"cli", 0xfa>;
def STI : Form<"sti", 0xfb>;
def CLD : Form<"cld", 0xfc>;
def STD : Form<"std", 0xfd>;

def : Pat<(i8 (trunc GR16:$src)), (EXTRACT_SUBREG GR16:$src, sub_lo)>;
def : Pat<(i16 (anyext GR8:$src)),
          (INSERT_SUBREG (i16 (IMPLICIT_DEF)), GR8:$src, sub_lo)>;
def : Pat<(i16 (zext GR8:$src)),
          (INSERT_SUBREG (MOVri16 0), GR8:$src, sub_lo)>;


// An explicit extension attribute requests a full word in the ABI.
def ExtendByte : CCIfType<[i8], CCIf<"ArgFlags.isSExt() || ArgFlags.isZExt()",
                                     CCPromoteToType<i16>>>;

def CC_I8086 : CallingConv<[
  CCIfByVal<CCPassByVal<2, 2>>,
  CCIfType<[i8], CCPromoteToType<i16>>,
  CCIfType<[i16], CCAssignToStack<2, 2>>
]>;

def RetCC_I8086 : CallingConv<[
  ExtendByte,
  CCIfType<[i8], CCAssignToReg<[AL]>>,
  CCIfType<[i16], CCAssignToReg<[AX, DX]>>
]>;

// BP has a dedicated frame save. Segment registers and SP are reserved.
def CSR_I8086 : CalleeSavedRegs<(add SI, DI, BP, DS, SP, SS, CS)>;

def I8086InstrInfo : InstrInfo;
def I8086 : Target {
  let InstructionSet = I8086InstrInfo;
}
