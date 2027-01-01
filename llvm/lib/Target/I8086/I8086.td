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

def ES : Reg<"es", 0>;
def CS : Reg<"cs", 1>;
def SS : Reg<"ss", 2>;
def DS : Reg<"ds", 3>;

def SR : RegisterClass<"I8086", [i16], 16, (add ES, CS, SS, DS)>;
def GR8 : RegisterClass<"I8086", [i8], 8,
                        (add AL, CL, DL, BL, AH, CH, DH, BH)>;
def GR16 : RegisterClass<"I8086", [i16], 16,
                         (add AX, CX, DX, BX, SI, DI, BP, SP)>;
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

multiclass Binary<string n, int op> {
  def rm8  : Form<n, op, "RM8", "R8">;
  def rm16 : Form<n, !add(op, 1), "RM16", "R16">;
  def mr8  : Form<n, !add(op, 2), "R8", "RM8">;
  def mr16 : Form<n, !add(op, 3), "R16", "RM16">;
}
multiclass ALU<string n, int g> : Binary<n, !mul(g, 8)> {
  def ai8  : Form<n, !add(!mul(g, 8), 4), "Acc8", "I8">;
  def ai16 : Form<n, !add(!mul(g, 8), 5), "Acc16", "I16">;
  def mi8  : Form<n, 0x80, "RM8", "I8", g>;
  def mi16 : Form<n, 0x81, "RM16", "I16", g>;
  def mis  : Form<n, 0x83, "RM16", "Signed8", g>;
}
defm ADD : ALU<"add", 0>;
defm OR  : ALU<"or", 1>;
defm ADC : ALU<"adc", 2>;
defm SBB : ALU<"sbb", 3>;
defm AND : ALU<"and", 4>;
defm SUB : ALU<"sub", 5>;
defm XOR : ALU<"xor", 6>;
defm CMP : ALU<"cmp", 7>;
defm MOV : Binary<"mov", 0x88>;
// The register-only copy uses the same encoding as MOVrm16.
def MOVrr16 : Instruction {
  let Namespace = "I8086";
  let OutOperandList = (outs GR16:$dst);
  let InOperandList = (ins GR16:$src);
  let isPseudo = 1;
  let isCodeGenOnly = 1;
  let isMoveReg = 1;
}
def MOVsr : Form<"mov", 0x8c, "RM16", "Seg">;
def MOVrs : Form<"mov", 0x8e, "Seg", "RM16">;
def MOVam8 : Form<"mov", 0xa0, "Acc8", "Addr8">;
def MOVam16 : Form<"mov", 0xa1, "Acc16", "Addr16">;
def MOVma8 : Form<"mov", 0xa2, "Addr8", "Acc8">;
def MOVma16 : Form<"mov", 0xa3, "Addr16", "Acc16">;
def MOVri8 : Form<"mov", 0xb0, "Op8", "I8">;
def MOVri16 : Form<"mov", 0xb8, "Op16", "I16"> {
  let OutOperandList = (outs GR16:$dst);
  let InOperandList = (ins i16imm:$imm);
  let Pattern = [(set GR16:$dst, imm:$imm)];
  let isMoveImm = 1;
  let isReMaterializable = 1;
}
def MOVmi8 : Form<"mov", 0xc6, "RM8", "I8", 0>;
def MOVmi16 : Form<"mov", 0xc7, "RM16", "I16", 0>;
def TEST8 : Form<"test", 0x84, "RM8", "R8">;
def TEST16 : Form<"test", 0x85, "RM16", "R16">;
def TESTai8 : Form<"test", 0xa8, "Acc8", "I8">;
def TESTai16 : Form<"test", 0xa9, "Acc16", "I16">;
def TESTmi8 : Form<"test", 0xf6, "RM8", "I8", 0>;
def TESTmi16 : Form<"test", 0xf7, "RM16", "I16", 0>;
def XCHG8 : Form<"xchg", 0x86, "RM8", "R8">;
def XCHG16 : Form<"xchg", 0x87, "RM16", "R16">;
def XCHGa : Form<"xchg", 0x90, "Acc16", "Op16">;
def LEA : Form<"lea", 0x8d, "R16", "Mem">;
def LES : Form<"les", 0xc4, "R16", "Mem">;
def LDS : Form<"lds", 0xc5, "R16", "Mem">;

def INC : Form<"inc", 0x40, "Op16">;
def DEC : Form<"dec", 0x48, "Op16">;
def PUSH : Form<"push", 0x50, "Op16">;
def POP : Form<"pop", 0x58, "Op16">;
def PUSHs : Form<"push", 0x06, "OpSeg">;
def POPs : Form<"pop", 0x07, "OpSeg">;
def PUSHm : Form<"push", 0xff, "RM16", "None", 6>;
def POPm : Form<"pop", 0x8f, "RM16", "None", 0>;
multiclass Unary<string n, int g, int op = 0xf6> {
  def b : Form<n, op, "RM8", "None", g>;
  def w : Form<n, !add(op, 1), "RM16", "None", g>;
}
defm INC : Unary<"inc", 0, 0xfe>;
defm DEC : Unary<"dec", 1, 0xfe>;
defm NOT : Unary<"not", 2>;
defm NEG : Unary<"neg", 3>;
defm MUL : Unary<"mul", 4>;
defm IMUL : Unary<"imul", 5>;
defm DIV : Unary<"div", 6>;
defm IDIV : Unary<"idiv", 7>;

multiclass Shift<string n, int g> {
  def b1 : Form<n, 0xd0, "RM8", "One", g>;
  def w1 : Form<n, 0xd1, "RM16", "One", g>;
  def bc : Form<n, 0xd2, "RM8", "Count", g>;
  def wc : Form<n, 0xd3, "RM16", "Count", g>;
}
defm ROL : Shift<"rol", 0>;
defm ROR : Shift<"ror", 1>;
defm RCL : Shift<"rcl", 2>;
defm RCR : Shift<"rcr", 3>;
defm SHL : Shift<"shl", 4>;
defm SHR : Shift<"shr", 5>;
defm SAR : Shift<"sar", 7>;
def ESC : Form<"esc", 0xd8, "Escape", "AnyRM">;

def IN8 : Form<"in", 0xe4, "Acc8", "I8">;
def IN16 : Form<"in", 0xe5, "Acc16", "I8">;
def OUT8 : Form<"out", 0xe6, "I8", "Acc8">;
def OUT16 : Form<"out", 0xe7, "I8", "Acc16">;
def INdx8 : Form<"in", 0xec, "Acc8", "Port">;
def INdx16 : Form<"in", 0xed, "Acc16", "Port">;
def OUTdx8 : Form<"out", 0xee, "Port", "Acc8">;
def OUTdx16 : Form<"out", 0xef, "Port", "Acc16">;

def CALL : Form<"call", 0xe8, "Rel16">;
def JMP : Form<"jmp", 0xe9, "Rel16">;
def JMPs : Form<"jmp", 0xeb, "Rel8">;
def CALLf : Form<"call", 0x9a, "FarPtr">;
def JMPf : Form<"jmp", 0xea, "FarPtr">;
def CALLm : Form<"call", 0xff, "RM16", "None", 2>;
def CALLfm : Form<"call", 0xff, "FarMem", "None", 3>;
def JMPm : Form<"jmp", 0xff, "RM16", "None", 4>;
def JMPfm : Form<"jmp", 0xff, "FarMem", "None", 5>;
def RETi : Form<"ret", 0xc2, "I16">;
def RETFi : Form<"retf", 0xca, "I16">;
def INT : Form<"int", 0xcd, "I8">;
def AAM : Form<"aam", 0xd4, "Ten">;
def AAD : Form<"aad", 0xd5, "Ten">;
def JO : Form<"jo", 0x70, "Rel8">;
def JNO : Form<"jno", 0x71, "Rel8">;
def JB : Form<"jb", 0x72, "Rel8">;
def JAE : Form<"jae", 0x73, "Rel8">;
def JE : Form<"je", 0x74, "Rel8">;
def JNE : Form<"jne", 0x75, "Rel8">;
def JBE : Form<"jbe", 0x76, "Rel8">;
def JA : Form<"ja", 0x77, "Rel8">;
def JS : Form<"js", 0x78, "Rel8">;
def JNS : Form<"jns", 0x79, "Rel8">;
def JP : Form<"jp", 0x7a, "Rel8">;
def JNP : Form<"jnp", 0x7b, "Rel8">;
def JL : Form<"jl", 0x7c, "Rel8">;
def JGE : Form<"jge", 0x7d, "Rel8">;
def JLE : Form<"jle", 0x7e, "Rel8">;
def JG : Form<"jg", 0x7f, "Rel8">;
def LOOPNE : Form<"loopne", 0xe0, "Rel8">;
def LOOPE : Form<"loope", 0xe1, "Rel8">;
def LOOP : Form<"loop", 0xe2, "Rel8">;
def JCXZ : Form<"jcxz", 0xe3, "Rel8">;
def DAA : Form<"daa", 0x27>;
def DAS : Form<"das", 0x2f>;
def AAA : Form<"aaa", 0x37>;
def AAS : Form<"aas", 0x3f>;
def NOP : Form<"nop", 0x90>;
def CBW : Form<"cbw", 0x98>;
def CWD : Form<"cwd", 0x99>;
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
def CMC : Form<"cmc", 0xf5>;
def CLC : Form<"clc", 0xf8>;
def STC : Form<"stc", 0xf9>;
def CLI : Form<"cli", 0xfa>;
def STI : Form<"sti", 0xfb>;
def CLD : Form<"cld", 0xfc>;
def STD : Form<"std", 0xfd>;

def RetCC_I8086 : CallingConv<[
  CCIfType<[i16], CCAssignToReg<[AX]>>
]>;

def I8086InstrInfo : InstrInfo;
def I8086 : Target {
  let InstructionSet = I8086InstrInfo;
}
