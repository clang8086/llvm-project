//===-- I8086ISelLowering.cpp - Intel 8086 code generation ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Subtarget.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/RuntimeLibcallUtil.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define GET_CALLING_CONV_IMPL
#include "I8086GenCallingConv.inc"

I8086TargetLowering::I8086TargetLowering(const TargetMachine &TM,
                                         const TargetSubtargetInfo &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i8, &I8086::GR8RegClass);
  addRegisterClass(MVT::i16, &I8086::GR16RegClass);
  computeRegisterProperties(STI.getRegisterInfo());
  setStackPointerRegisterToSaveRestore(I8086::SP);
  setPrefFunctionAlignment(Align(1));
  setBooleanContents(ZeroOrOneBooleanContent);
  for (MVT VT : {MVT::i8, MVT::i16}) {
    setOperationAction({ISD::BR_CC, ISD::SETCC, ISD::SELECT_CC}, VT, Custom);
    setOperationAction(ISD::SELECT, VT, Expand);
  }
  setOperationAction(ISD::BRCOND, MVT::Other, Expand);
  setOperationAction(ISD::BR_JT, MVT::Other, Expand);
  setOperationAction({ISD::ADDC, ISD::ADDE, ISD::SUBC, ISD::SUBE}, MVT::i16,
                     Legal);
  for (MVT VT : {MVT::i32, MVT::i64}) {
    // Prefer the runtime over the type legalizer's inline partial products.
    setOperationAction(ISD::MUL, VT, Custom);
    setOperationAction(ISD::CTPOP, VT, LibCall);
  }
  for (MVT VT : {MVT::i8, MVT::i16})
    setOperationAction({ISD::CTPOP, ISD::CTTZ, ISD::CTLZ, ISD::BSWAP}, VT,
                       Expand);
  setOperationAction({ISD::SHL_PARTS, ISD::SRL_PARTS, ISD::SRA_PARTS}, MVT::i16,
                     Expand);
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i8, Custom);
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i1, Expand);
  // Use the two-result instructions even when only one result is needed.
  for (MVT VT : {MVT::i8, MVT::i16})
    for (unsigned Opc : {ISD::MUL, ISD::MULHU, ISD::MULHS, ISD::SDIV, ISD::UDIV,
                         ISD::SREM, ISD::UREM})
      setOperationAction(Opc, VT, Expand);
  setOperationAction(ISD::SDIVREM, MVT::i8, Custom);
  setOperationAction(ISD::SDIVREM, MVT::i16, Custom);
  for (unsigned Ext : {ISD::EXTLOAD, ISD::ZEXTLOAD, ISD::SEXTLOAD}) {
    setLoadExtAction(Ext, MVT::i16, MVT::i8, Expand);
    setLoadExtAction(Ext, MVT::i16, MVT::i1, Promote);
    setLoadExtAction(Ext, MVT::i8, MVT::i1, Promote);
  }
  setTruncStoreAction(MVT::i16, MVT::i8, Expand);
  setMinStackArgumentAlignment(Align(2));
  setOperationAction(ISD::DYNAMIC_STACKALLOC, MVT::i16, Expand);
  setOperationAction({ISD::STACKSAVE, ISD::STACKRESTORE}, MVT::Other, Expand);
  setOperationAction({ISD::FRAMEADDR, ISD::RETURNADDR}, MVT::i16, Custom);
  setOperationAction(ISD::VASTART, MVT::Other, Custom);
  setOperationAction({ISD::VAARG, ISD::VACOPY, ISD::VAEND}, MVT::Other, Expand);
  setOperationPromotedToType(ISD::VAARG, MVT::i8, MVT::i16);
  setMaxAtomicSizeInBitsSupported(0);
}

std::pair<unsigned, const TargetRegisterClass *>
I8086TargetLowering::getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                                                  StringRef Constraint,
                                                  MVT VT) const {
  if (Constraint == "r") {
    if (VT == MVT::i8)
      return {0, &I8086::GR8RegClass};
    if (VT == MVT::i16)
      return {0, &I8086::GR16RegClass};
  }
  return TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
}

TargetLowering::ShiftLegalizationStrategy
I8086TargetLowering::preferredShiftLegalizationStrategy(
    SelectionDAG &DAG, SDNode *N, unsigned ExpansionFactor) const {
  if (N->getValueType(0) == MVT::i32 || N->getValueType(0) == MVT::i64)
    return ShiftLegalizationStrategy::LowerToLibcall;
  return TargetLowering::preferredShiftLegalizationStrategy(DAG, N,
                                                            ExpansionFactor);
}

void I8086TargetLowering::ReplaceNodeResults(SDNode *N,
                                             SmallVectorImpl<SDValue> &Results,
                                             SelectionDAG &DAG) const {
  assert(N->getOpcode() == ISD::MUL && "Unexpected custom result");
  EVT VT = N->getValueType(0);
  auto Impl = DAG.getLibcalls().getLibcallImpl(RTLIB::getMUL(VT));
  if (Impl == RTLIB::Unsupported)
    return;
  SDValue Args[] = {N->getOperand(0), N->getOperand(1)};
  MakeLibCallOptions Options;
  Results.push_back(makeLibCall(DAG, Impl, VT, Args, Options, SDLoc(N)).first);
}

static unsigned branchOpcode(ISD::CondCode CC) {
  switch (CC) {
  case ISD::SETEQ:
    return I8086::JE;
  case ISD::SETNE:
    return I8086::JNE;
  case ISD::SETLT:
    return I8086::JL;
  case ISD::SETLE:
    return I8086::JLE;
  case ISD::SETGT:
    return I8086::JG;
  case ISD::SETGE:
    return I8086::JGE;
  case ISD::SETULT:
    return I8086::JB;
  case ISD::SETULE:
    return I8086::JBE;
  case ISD::SETUGT:
    return I8086::JA;
  case ISD::SETUGE:
    return I8086::JAE;
  default:
    llvm_unreachable("Unexpected integer comparison");
  }
}

static SDValue lowerComparison(SDValue Op, SelectionDAG &DAG) {
  SDLoc DL(Op);
  bool IsBranch = Op.getOpcode() == ISD::BR_CC;
  bool IsSelect = Op.getOpcode() == ISD::SELECT_CC;
  SDValue LHS = Op.getOperand(IsBranch ? 2 : 0);
  SDValue RHS = Op.getOperand(IsBranch ? 3 : 1);
  unsigned CCIndex = IsBranch ? 1 : (IsSelect ? 4 : 2);
  auto CC = cast<CondCodeSDNode>(Op.getOperand(CCIndex))->get();
  unsigned Opc = branchOpcode(CC);
  SDValue Glue;
  if (isNullConstant(RHS)) {
    // TEST clears CF and OF. Fold a masked zero test into the instruction,
    // or test a value against itself without changing it.
    SDValue Mask = LHS.getOpcode() == ISD::TRUNCATE ? LHS.getOperand(0) : LHS;
    if (Mask.getOpcode() == ISD::AND) {
      EVT VT = LHS.getValueType();
      LHS = DAG.getZExtOrTrunc(Mask.getOperand(0), DL, VT);
      RHS = DAG.getZExtOrTrunc(Mask.getOperand(1), DL, VT);
    } else {
      RHS = LHS;
    }
    Glue = DAG.getNode(I8086ISD::TEST, DL, MVT::Glue, LHS, RHS);
    if (CC == ISD::SETLT)
      Opc = I8086::JS;
    else if (CC == ISD::SETGE)
      Opc = I8086::JNS;
  } else {
    Glue = DAG.getNode(I8086ISD::CMP, DL, MVT::Glue, LHS, RHS);
  }
  SDValue Cond = DAG.getTargetConstant(Opc, DL, MVT::i16);
  if (IsBranch)
    return DAG.getNode(I8086ISD::BR_CC, DL, MVT::Other, Op.getOperand(0),
                       Op.getOperand(4), Cond, Glue);
  EVT VT = Op.getValueType();
  SDValue True = IsSelect ? Op.getOperand(2) : DAG.getConstant(1, DL, VT);
  SDValue False = IsSelect ? Op.getOperand(3) : DAG.getConstant(0, DL, VT);
  return DAG.getNode(I8086ISD::SELECT_CC, DL, VT, True, False, Cond, Glue);
}

MachineBasicBlock *
I8086TargetLowering::EmitInstrWithCustomInserter(MachineInstr &MI,
                                                 MachineBasicBlock *MBB) const {
  assert(
      (MI.getOpcode() == I8086::Select8 || MI.getOpcode() == I8086::Select16) &&
      "Expected select");
  MachineFunction &MF = *MBB->getParent();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  const BasicBlock *BB = MBB->getBasicBlock();
  // The true edge jumps to the join, while the false edge falls through.
  // PHI elimination inserts the copies needed on each path.
  auto *FalseBB = MF.CreateMachineBasicBlock(BB);
  auto *JoinBB = MF.CreateMachineBasicBlock(BB);
  auto Next = std::next(MBB->getIterator());
  MF.insert(Next, FalseBB);
  MF.insert(Next, JoinBB);
  // The select can split a call sequence between argument pushes.
  unsigned CallFrameSize = TII.getCallFrameSizeAt(MI);
  FalseBB->setCallFrameSize(CallFrameSize);
  JoinBB->setCallFrameSize(CallFrameSize);
  JoinBB->splice(JoinBB->begin(), MBB, std::next(MI.getIterator()), MBB->end());
  JoinBB->transferSuccessorsAndUpdatePHIs(MBB);
  MBB->addSuccessor(FalseBB);
  MBB->addSuccessor(JoinBB);
  FalseBB->addSuccessor(JoinBB);
  const DebugLoc &DL = MI.getDebugLoc();
  BuildMI(MBB, DL, TII.get(MI.getOperand(3).getImm())).addMBB(JoinBB);
  BuildMI(*JoinBB, JoinBB->begin(), DL, TII.get(TargetOpcode::PHI),
          MI.getOperand(0).getReg())
      .addReg(MI.getOperand(1).getReg())
      .addMBB(MBB)
      .addReg(MI.getOperand(2).getReg())
      .addMBB(FalseBB);
  MI.eraseFromParent();
  return JoinBB;
}

// Selection can narrow an asm operand's virtual register in place, e.g.
// when a separate use extracts the low byte. Restore the declared class
// before allocation, leaving the constrained uses on the original register.
void I8086TargetLowering::finalizeLowering(MachineFunction &MF) const {
  auto &MRI = MF.getRegInfo();
  const auto &TII = *MF.getSubtarget().getInstrInfo();
  const auto &TRI = *MF.getSubtarget().getRegisterInfo();
  for (auto &MBB : MF)
    for (auto &MI : MBB) {
      if (!MI.isInlineAsm())
        continue;
      for (unsigned I = InlineAsm::MIOp_FirstOperand; I < MI.getNumOperands(); ++I) {
        auto &MO = MI.getOperand(I);
        if (!MO.isReg() || !MO.getReg().isVirtual() || MO.getSubReg())
          continue;
        Register Old = MO.getReg();
        const auto *Wanted = MI.getRegClassConstraint(I, &TII, &TRI);
        if (!Wanted || MRI.getRegClass(Old)->getNumRegs() >= Wanted->getNumRegs())
          continue;
        // A goto output may be live on multiple edges.
        if (MO.isDef() && MI.getOpcode() == TargetOpcode::INLINEASM_BR)
          continue;
        Register Wide = MRI.createVirtualRegister(Wanted);
        if (MO.isDef())
          BuildMI(MBB, std::next(MI.getIterator()), MI.getDebugLoc(),
                  TII.get(TargetOpcode::COPY), Old).addReg(Wide);
        else {
          BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Wide)
              .addReg(Old);
          MO.setIsKill(false);
        }
        MO.setReg(Wide);
      }
    }
  TargetLowering::finalizeLowering(MF);
}

SDValue I8086TargetLowering::LowerOperation(SDValue Op,
                                            SelectionDAG &DAG) const {
  if (Op.getOpcode() == ISD::BR_CC || Op.getOpcode() == ISD::SETCC ||
      Op.getOpcode() == ISD::SELECT_CC)
    return lowerComparison(Op, DAG);
  if (Op.getOpcode() == ISD::FRAMEADDR || Op.getOpcode() == ISD::RETURNADDR) {
    MachineFrameInfo &MFI = DAG.getMachineFunction().getFrameInfo();
    if (Op.getConstantOperandVal(0) != 0)
      report_fatal_error("I8086 supports only the current frame");
    if (Op.getOpcode() == ISD::FRAMEADDR) {
      MFI.setFrameAddressIsTaken(true);
      return DAG.getCopyFromReg(DAG.getEntryNode(), SDLoc(Op), I8086::BP,
                                MVT::i16);
    }
    MFI.setReturnAddressIsTaken(true);
    int FI = MFI.CreateFixedObject(2, 0, true);
    return DAG.getLoad(
        MVT::i16, SDLoc(Op), DAG.getEntryNode(),
        DAG.getFrameIndex(FI, MVT::i16),
        MachinePointerInfo::getFixedStack(DAG.getMachineFunction(), FI));
  }
  if (Op.getOpcode() == ISD::SDIVREM) {
    SDLoc DL(Op);
    SDValue LHS = Op.getOperand(0), RHS = Op.getOperand(1);
    SDVTList Words = DAG.getVTList(MVT::i16, MVT::i16);
    // Original 8086 IDIV faults on the most negative quotient. Widen
    // byte divisions so all defined results fit in a word.
    if (Op.getValueType() == MVT::i8) {
      SDValue Div = DAG.getNode(I8086ISD::SDIVREM, DL, Words,
                                DAG.getSExtOrTrunc(LHS, DL, MVT::i16),
                                DAG.getSExtOrTrunc(RHS, DL, MVT::i16));
      return DAG.getMergeValues(
          {DAG.getNode(ISD::TRUNCATE, DL, MVT::i8, Div),
           DAG.getNode(ISD::TRUNCATE, DL, MVT::i8, Div.getValue(1))}, DL);
    }
    // The only defined word case is -32768 / 1. Substitute a safe
    // dividend for division by one and return the original quotient.
    if (isa<ConstantSDNode>(RHS) && !isOneConstant(RHS))
      return DAG.getNode(I8086ISD::SDIVREM, DL, Words, LHS, RHS);
    SDValue One = DAG.getConstant(1, DL, MVT::i16);
    SDValue Safe = DAG.getSelectCC(DL, RHS, One, DAG.getConstant(0, DL, MVT::i16),
                                   LHS, ISD::SETEQ);
    SDValue Div = DAG.getNode(I8086ISD::SDIVREM, DL, Words, Safe, RHS);
    SDValue Quot = DAG.getSelectCC(DL, RHS, One, LHS, Div, ISD::SETEQ);
    return DAG.getMergeValues({Quot, Div.getValue(1)}, DL);
  }
  if (Op.getOpcode() == ISD::VASTART) {
    const auto *Info =
        DAG.getMachineFunction().getInfo<I8086MachineFunctionInfo>();
    SDValue First = DAG.getFrameIndex(Info->VarArgsFI, MVT::i16);
    const Value *List = cast<SrcValueSDNode>(Op.getOperand(2))->getValue();
    return DAG.getStore(Op.getOperand(0), SDLoc(Op), First, Op.getOperand(1),
                        MachinePointerInfo(List));
  }
  assert(Op.getOpcode() == ISD::SIGN_EXTEND_INREG &&
         "Unexpected custom operation");
  SDLoc DL(Op);
  SDValue Byte = DAG.getNode(ISD::TRUNCATE, DL, MVT::i8, Op.getOperand(0));
  return DAG.getNode(ISD::SIGN_EXTEND, DL, MVT::i16, Byte);
}

// Bytes occupy a word in the argument area. An unannotated byte has
// unspecified upper bits, so only assert an extension when required.
static SDValue unpackValue(SelectionDAG &DAG, const SDLoc &DL,
                           const CCValAssign &VA, SDValue Value) {
  if (VA.getLocInfo() == CCValAssign::Full)
    return Value;
  if (VA.getLocInfo() == CCValAssign::SExt ||
      VA.getLocInfo() == CCValAssign::ZExt) {
    unsigned Assert = VA.getLocInfo() == CCValAssign::SExt ? ISD::AssertSext
                                                           : ISD::AssertZext;
    Value = DAG.getNode(Assert, DL, VA.getLocVT(), Value,
                        DAG.getValueType(VA.getValVT()));
  }
  return DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), Value);
}

static SDValue packValue(SelectionDAG &DAG, const SDLoc &DL,
                         const CCValAssign &VA, SDValue Value) {
  if (VA.getLocInfo() == CCValAssign::Full)
    return Value;
  unsigned Ext = VA.getLocInfo() == CCValAssign::SExt ? ISD::SIGN_EXTEND
                                                      : ISD::ZERO_EXTEND;
  return DAG.getNode(Ext, DL, VA.getLocVT(), Value);
}

static SDValue loadSlot(SelectionDAG &DAG, const SDLoc &DL, SDValue Chain,
                        int FI) {
  return DAG.getLoad(
      MVT::i16, DL, Chain, DAG.getFrameIndex(FI, MVT::i16),
      MachinePointerInfo::getFixedStack(DAG.getMachineFunction(), FI));
}

void I8086TargetLowering::HandleByVal(CCState *State, unsigned &Size,
                                      Align Alignment) const {
  if (Alignment > Align(2))
    report_fatal_error("I8086 byval alignment exceeds word alignment");
}

bool I8086TargetLowering::allowsMisalignedMemoryAccesses(
    EVT VT, unsigned AddrSpace, Align Alignment, MachineMemOperand::Flags Flags,
    unsigned *Fast) const {
  // Packed aggregates may contain words at odd addresses.
  if (Fast)
    *Fast = 0;
  return AddrSpace == 0 && VT == MVT::i16;
}

SDValue I8086TargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  MachineFunction &MF = DAG.getMachineFunction();
  // Optimized internal functions use fastcc. Both conventions use cdecl.
  if (CallConv != CallingConv::C && CallConv != CallingConv::Fast)
    report_fatal_error("I8086 only supports C and fast calling conventions");
  auto *Info = MF.getInfo<I8086MachineFunctionInfo>();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  SmallVector<CCValAssign, 8> Locs;
  CCState State(CallConv, IsVarArg, MF, Locs, *DAG.getContext());
  State.AnalyzeFormalArguments(Ins, CC_I8086);
  // The displacement from BP includes the saved BP and the return address.
  if (State.getStackSize() > 32764)
    report_fatal_error("I8086 incoming argument area is too large");

  // The incoming SP points at the two-byte near return address.
  for (const CCValAssign &VA : Locs) {
    const auto &Flags = Ins[VA.getValNo()].Flags;
    unsigned Size = Flags.isByVal() ? std::max(2u, Flags.getByValSize()) : 2;
    int FI =
        MFI.CreateFixedObject(Size, 2 + VA.getLocMemOffset(), !Flags.isByVal());
    if (Flags.isByVal()) {
      InVals.push_back(DAG.getFrameIndex(FI, MVT::i16));
      continue;
    }
    if (Flags.isSRet())
      Info->SRetFI = FI;
    SDValue Value = loadSlot(DAG, DL, Chain, FI);
    InVals.push_back(unpackValue(DAG, DL, VA, Value));
  }
  if (IsVarArg)
    Info->VarArgsFI = MFI.CreateFixedObject(2, 2 + State.getStackSize(), true);
  return Chain;
}

bool I8086TargetLowering::CanLowerReturn(
    CallingConv::ID CallConv, MachineFunction &MF, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs, LLVMContext &Context,
    const Type *RetTy) const {
  // Let SelectionDAG insert the first, hidden near pointer on both sides
  // of aggregate calls, even when the entire aggregate would fit in AX.
  if (RetTy && RetTy->isAggregateType())
    return false;
  SmallVector<CCValAssign, 2> Locs;
  CCState State(CallConv, IsVarArg, MF, Locs, Context);
  return State.CheckReturn(Outs, RetCC_I8086);
}

SDValue
I8086TargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CallConv,
                                 bool IsVarArg,
                                 const SmallVectorImpl<ISD::OutputArg> &Outs,
                                 const SmallVectorImpl<SDValue> &OutVals,
                                 const SDLoc &DL, SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  SmallVector<CCValAssign, 2> Locs;
  CCState State(CallConv, IsVarArg, MF, Locs, *DAG.getContext());
  State.AnalyzeReturn(Outs, RetCC_I8086);
  SmallVector<SDValue, 4> Ops(1, Chain);
  SDValue Glue;
  auto CopyResult = [&](Register Reg, SDValue Value) {
    Chain = DAG.getCopyToReg(Chain, DL, Reg, Value, Glue);
    Glue = Chain.getValue(1);
    Ops.push_back(DAG.getRegister(Reg, Value.getValueType()));
  };
  for (const CCValAssign &VA : Locs)
    CopyResult(VA.getLocReg(), packValue(DAG, DL, VA, OutVals[VA.getValNo()]));

  // Explicit sret and automatic aggregate demotion both return the pointer.
  if (auto FI = MF.getInfo<I8086MachineFunctionInfo>()->SRetFI)
    CopyResult(I8086::AX, loadSlot(DAG, DL, Chain, *FI));

  Ops[0] = Chain;
  if (Glue.getNode())
    Ops.push_back(Glue);
  return DAG.getNode(I8086ISD::RET_GLUE, DL, MVT::Other, Ops);
}

// Push an in-memory byval argument from its last word to its first. Never
// read past an odd-sized object to fill the padding byte.
static SDValue pushByVal(SelectionDAG &DAG, const SDLoc &DL, SDValue Chain,
                         SDValue Address, unsigned Size) {
  if (!Size)
    return DAG.getNode(I8086ISD::PUSH, DL, MVT::Other, Chain,
                       DAG.getConstant(0, DL, MVT::i16));
  for (unsigned End = alignTo(Size, 2); End; End -= 2) {
    unsigned Offset = End - 2;
    SDValue Ptr =
        DAG.getObjectPtrOffset(DL, Address, TypeSize::getFixed(Offset));
    SDValue Word =
        End <= Size ? DAG.getLoad(MVT::i16, DL, Chain, Ptr,
                                  MachinePointerInfo(), Align(1))
                    : DAG.getExtLoad(ISD::ZEXTLOAD, DL, MVT::i16, Chain, Ptr,
                                     MachinePointerInfo(), MVT::i8, Align(1));
    Chain = DAG.getNode(I8086ISD::PUSH, DL, MVT::Other, Word.getValue(1), Word);
  }
  return Chain;
}

SDValue I8086TargetLowering::LowerCall(CallLoweringInfo &CLI,
                                       SmallVectorImpl<SDValue> &InVals) const {
  if (CLI.CallConv != CallingConv::C && CLI.CallConv != CallingConv::Fast)
    report_fatal_error("I8086 only supports C and fast calling conventions");
  if (CLI.CB && CLI.CB->isMustTailCall())
    report_fatal_error("I8086 does not support musttail calls");
  CLI.IsTailCall = false;
  SelectionDAG &DAG = CLI.DAG;
  const SDLoc &DL = CLI.DL;
  MachineFunction &MF = DAG.getMachineFunction();
  SmallVector<CCValAssign, 8> Locs;
  CCState State(CLI.CallConv, CLI.IsVarArg, MF, Locs, *DAG.getContext());
  State.AnalyzeCallOperands(CLI.Outs, CC_I8086);
  if (State.getStackSize() > 32764)
    report_fatal_error("I8086 outgoing argument area is too large");
  unsigned Bytes = State.getStackSize();
  SDValue Chain = DAG.getCALLSEQ_START(CLI.Chain, Bytes, 0, DL);
  for (const CCValAssign &VA : llvm::reverse(Locs)) {
    unsigned I = VA.getValNo();
    SDValue Value = CLI.OutVals[I];
    if (CLI.Outs[I].Flags.isByVal()) {
      Chain =
          pushByVal(DAG, DL, Chain, Value, CLI.Outs[I].Flags.getByValSize());
      continue;
    }
    Chain = DAG.getNode(I8086ISD::PUSH, DL, MVT::Other, Chain,
                        packValue(DAG, DL, VA, Value));
  }

  SDValue Callee = CLI.Callee;
  if (auto *GA = dyn_cast<GlobalAddressSDNode>(Callee))
    Callee = DAG.getTargetGlobalAddress(GA->getGlobal(), DL, MVT::i16,
                                        GA->getOffset());
  else if (auto *ES = dyn_cast<ExternalSymbolSDNode>(Callee))
    Callee = DAG.getTargetExternalSymbol(ES->getSymbol(), MVT::i16);

  const auto *TRI = MF.getSubtarget().getRegisterInfo();
  SDValue Mask =
      DAG.getRegisterMask(TRI->getCallPreservedMask(MF, CLI.CallConv));
  Chain = DAG.getNode(I8086ISD::CALL, DL, DAG.getVTList(MVT::Other, MVT::Glue),
                      Chain, Callee, Mask);
  Chain = DAG.getCALLSEQ_END(Chain, Bytes, 0, Chain.getValue(1), DL);

  Locs.clear();
  CCState Results(CLI.CallConv, CLI.IsVarArg, MF, Locs, *DAG.getContext());
  Results.AnalyzeCallResult(CLI.Ins, RetCC_I8086);
  SDValue Glue = Chain.getValue(1);
  for (const CCValAssign &VA : Locs) {
    SDValue Value =
        DAG.getCopyFromReg(Chain, DL, VA.getLocReg(), VA.getLocVT(), Glue);
    Chain = Value.getValue(1);
    Glue = Value.getValue(2);
    InVals.push_back(unpackValue(DAG, DL, VA, Value));
  }
  return Chain;
}
