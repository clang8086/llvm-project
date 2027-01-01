//===-- I8086ISelLowering.cpp - Intel 8086 code generation ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Subtarget.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define GET_CALLING_CONV_IMPL
#include "I8086GenCallingConv.inc"

I8086TargetLowering::I8086TargetLowering(const TargetMachine &TM,
                                         const TargetSubtargetInfo &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i16, &I8086::GR16RegClass);
  computeRegisterProperties(STI.getRegisterInfo());
  setStackPointerRegisterToSaveRestore(I8086::SP);
  setPrefFunctionAlignment(Align(1));
}

SDValue I8086TargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  if (!Ins.empty() || IsVarArg)
    report_fatal_error("I8086 function arguments are not supported");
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
    report_fatal_error("I8086 only supports a single 16-bit return value");
  if (Locs.empty())
    return DAG.getNode(I8086ISD::RET_GLUE, DL, MVT::Other, Chain);

  const CCValAssign &VA = Locs.front();
  Chain =
      DAG.getCopyToReg(Chain, DL, VA.getLocReg(), OutVals.front(), SDValue());
  // Keep the result live through the near return.
  return DAG.getNode(I8086ISD::RET_GLUE, DL, MVT::Other, Chain,
                     DAG.getRegister(VA.getLocReg(), VA.getLocVT()),
                     Chain.getValue(1));
}
