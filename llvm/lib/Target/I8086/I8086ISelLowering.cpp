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
  setMaxAtomicSizeInBitsSupported(0);
}

SDValue I8086TargetLowering::LowerOperation(SDValue Op,
                                            SelectionDAG &DAG) const {
  assert(Op.getOpcode() == ISD::SIGN_EXTEND_INREG &&
         "Unexpected custom operation");
  SDLoc DL(Op);
  SDValue Byte = DAG.getNode(ISD::TRUNCATE, DL, MVT::i8, Op.getOperand(0));
  return DAG.getNode(ISD::SIGN_EXTEND, DL, MVT::i16, Byte);
}

SDValue I8086TargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  if (IsVarArg || Ins.size() > 4 ||
      llvm::any_of(Ins, [](const ISD::InputArg &Arg) {
        return Arg.Flags.isSplit() || Arg.Flags.isByVal() || Arg.Flags.isSRet();
      }))
    report_fatal_error(
        "I8086 supports up to four byte or word register arguments");

  MachineFunction &MF = DAG.getMachineFunction();
  SmallVector<CCValAssign, 4> Locs;
  CCState State(CallConv, IsVarArg, MF, Locs, *DAG.getContext());
  State.AnalyzeFormalArguments(Ins, CC_I8086);
  for (const CCValAssign &VA : Locs) {
    MVT VT = VA.getLocVT();
    Register VReg = MF.addLiveIn(VA.getLocReg(), getRegClassFor(VT));
    SDValue Value = DAG.getCopyFromReg(Chain, DL, VReg, VT);
    if (VA.getLocInfo() != CCValAssign::Full) {
      unsigned Assert = VA.getLocInfo() == CCValAssign::SExt ? ISD::AssertSext
                                                             : ISD::AssertZext;
      Value =
          DAG.getNode(Assert, DL, VT, Value, DAG.getValueType(VA.getValVT()));
      Value = DAG.getNode(ISD::TRUNCATE, DL, VA.getValVT(), Value);
    }
    InVals.push_back(Value);
  }
  return Chain;
}

SDValue
I8086TargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CallConv,
                                 bool IsVarArg,
                                 const SmallVectorImpl<ISD::OutputArg> &Outs,
                                 const SmallVectorImpl<SDValue> &OutVals,
                                 const SDLoc &DL, SelectionDAG &DAG) const {
  SmallVector<CCValAssign, 1> Locs;
  CCState State(CallConv, IsVarArg, DAG.getMachineFunction(), Locs,
                *DAG.getContext());
  if (!State.CheckReturn(Outs, RetCC_I8086))
    report_fatal_error(
        "I8086 only supports a single byte or word return value");
  if (Locs.empty())
    return DAG.getNode(I8086ISD::RET_GLUE, DL, MVT::Other, Chain);

  const CCValAssign &VA = Locs.front();
  SDValue Value = OutVals.front();
  if (VA.getLocInfo() != CCValAssign::Full) {
    unsigned Ext = VA.getLocInfo() == CCValAssign::SExt ? ISD::SIGN_EXTEND
                                                        : ISD::ZERO_EXTEND;
    Value = DAG.getNode(Ext, DL, VA.getLocVT(), Value);
  }
  Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(), Value, SDValue());
  // Keep the result live through the near return.
  return DAG.getNode(I8086ISD::RET_GLUE, DL, MVT::Other, Chain,
                     DAG.getRegister(VA.getLocReg(), VA.getLocVT()),
                     Chain.getValue(1));
}
