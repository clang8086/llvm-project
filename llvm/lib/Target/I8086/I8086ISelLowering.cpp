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
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i8, Custom);
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i1, Expand);
  // Use the two-result instructions even when only one result is needed.
  for (MVT VT : {MVT::i8, MVT::i16})
    for (unsigned Opc : {ISD::MUL, ISD::MULHU, ISD::MULHS, ISD::SDIV, ISD::UDIV,
                         ISD::SREM, ISD::UREM})
      setOperationAction(Opc, VT, Expand);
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

SDValue I8086TargetLowering::LowerOperation(SDValue Op,
                                            SelectionDAG &DAG) const {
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
  if (CallConv != CallingConv::C)
    report_fatal_error("I8086 only supports the C calling convention");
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
  if (CLI.CallConv != CallingConv::C)
    report_fatal_error("I8086 only supports the C calling convention");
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
