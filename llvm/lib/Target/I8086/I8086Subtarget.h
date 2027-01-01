//===-- I8086Subtarget.h - Intel 8086 code generation -----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_I8086_I8086SUBTARGET_H
#define LLVM_LIB_TARGET_I8086_I8086SUBTARGET_H

#include "MCTargetDesc/I8086MCTargetDesc.h"
#include "llvm/CodeGen/SelectionDAGTargetInfo.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetLowering.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include <optional>

#define GET_REGINFO_HEADER
#include "I8086GenRegisterInfo.inc"
#define GET_INSTRINFO_HEADER
#include "I8086GenInstrInfo.inc"
#define GET_SUBTARGETINFO_HEADER
#include "I8086GenSubtargetInfo.inc"

namespace llvm {
namespace I8086ISD {
enum NodeType {
  RET_GLUE = ISD::BUILTIN_OP_END,
  CALL,
  PUSH,
  CMP,
  TEST,
  BR_CC,
  SELECT_CC,
  SDIVREM
};
}

struct I8086MachineFunctionInfo final : MachineFunctionInfo {
  // Incoming arguments occupy fixed objects with negative frame indices.
  std::optional<int> SRetFI;
  int VarArgsFI = 0;
  I8086MachineFunctionInfo(const Function &F, const TargetSubtargetInfo *STI) {}
};

class I8086RegisterInfo final : public I8086GenRegisterInfo {
public:
  I8086RegisterInfo();
  const MCPhysReg *getCalleeSavedRegs(const MachineFunction *MF) const override;
  const uint32_t *getCallPreservedMask(const MachineFunction &MF,
                                       CallingConv::ID CC) const override;
  bool isAsmClobberable(const MachineFunction &MF,
                        MCRegister Reg) const override {
    return Reg != I8086::SP;
  }
  bool isInlineAsmReadOnlyReg(const MachineFunction &MF,
                              MCRegister Reg) const override {
    // Explicit inputs and outputs cannot share a live frame base. Unlike
    // clobbers, these can overwrite the base before the asm even starts.
    return Reg == I8086::BP || (Reg == I8086::DI && hasStackRealignment(MF));
  }
  BitVector getReservedRegs(const MachineFunction &MF) const override;
  const TargetRegisterClass *getPointerRegClass(unsigned Kind) const override;
  bool eliminateFrameIndex(MachineBasicBlock::iterator II, int SPAdj,
                           unsigned FIOperandNum,
                           RegScavenger *RS) const override;
  bool shouldCoalesce(MachineInstr *MI, const TargetRegisterClass *SrcRC,
                      unsigned SubReg, const TargetRegisterClass *DstRC,
                      unsigned DstSubReg, const TargetRegisterClass *NewRC,
                      LiveIntervals &LIS) const override;
  Register getFrameRegister(const MachineFunction &MF) const override;
};

class I8086InstrInfo final : public I8086GenInstrInfo {
public:
  I8086InstrInfo(const TargetSubtargetInfo &STI, const I8086RegisterInfo &RI);
  unsigned getInstSizeInBytes(const MachineInstr &MI) const override;
  bool isBranchOffsetInRange(unsigned Opcode, int64_t Offset) const override;
  MachineBasicBlock *getBranchDestBlock(const MachineInstr &MI) const override;
  bool analyzeBranch(MachineBasicBlock &MBB, MachineBasicBlock *&TBB,
                     MachineBasicBlock *&FBB,
                     SmallVectorImpl<MachineOperand> &Cond,
                     bool AllowModify) const override;
  unsigned insertBranch(MachineBasicBlock &MBB, MachineBasicBlock *TBB,
                        MachineBasicBlock *FBB, ArrayRef<MachineOperand> Cond,
                        const DebugLoc &DL, int *BytesAdded) const override;
  unsigned removeBranch(MachineBasicBlock &MBB,
                        int *BytesRemoved) const override;
  bool
  reverseBranchCondition(SmallVectorImpl<MachineOperand> &Cond) const override;
  void copyPhysReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                   const DebugLoc &DL, Register DestReg, Register SrcReg,
                   bool KillSrc, bool RenamableDest,
                   bool RenamableSrc) const override;
  void storeRegToStackSlot(MachineBasicBlock &MBB,
                           MachineBasicBlock::iterator I, Register SrcReg,
                           bool IsKill, int FI, const TargetRegisterClass *RC,
                           Register VReg,
                           MachineInstr::MIFlag Flags) const override;
  void loadRegFromStackSlot(MachineBasicBlock &MBB,
                            MachineBasicBlock::iterator I, Register DestReg,
                            int FI, const TargetRegisterClass *RC,
                            Register VReg, unsigned SubReg,
                            MachineInstr::MIFlag Flags) const override;
};

class I8086FrameLowering final : public TargetFrameLowering {
  bool hasFPImpl(const MachineFunction &MF) const override;

public:
  I8086FrameLowering();
  bool canSimplifyCallFramePseudos(const MachineFunction &MF) const override {
    return true;
  }
  bool hasReservedCallFrame(const MachineFunction &MF) const override {
    return false;
  }
  StackOffset getFrameIndexReference(const MachineFunction &MF, int FI,
                                     Register &FrameReg) const override;
  MachineBasicBlock::iterator
  eliminateCallFramePseudoInstr(MachineFunction &MF, MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator I) const override;
  void processFunctionBeforeFrameIndicesReplaced(
      MachineFunction &MF, RegScavenger *RS) const override;
  void emitPrologue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
  void emitEpilogue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
};

class I8086TargetLowering final : public TargetLowering {
public:
  I8086TargetLowering(const TargetMachine &TM, const TargetSubtargetInfo &STI);
  std::pair<unsigned, const TargetRegisterClass *>
  getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                               StringRef Constraint, MVT VT) const override;
  EVT getSetCCResultType(const DataLayout &DL, LLVMContext &Context,
                         EVT VT) const override {
    // Even illegal vectors need a result type during scalarization.
    return VT.isVector() ? VT.changeVectorElementTypeToInteger() : MVT::i16;
  }
  MVT getScalarShiftAmountTy(const DataLayout &DL, EVT VT) const override {
    return MVT::i8;
  }
  ShiftLegalizationStrategy
  preferredShiftLegalizationStrategy(SelectionDAG &DAG, SDNode *N,
                                     unsigned ExpansionFactor) const override;
  void ReplaceNodeResults(SDNode *N, SmallVectorImpl<SDValue> &Results,
                          SelectionDAG &DAG) const override;
  bool isOffsetFoldingLegal(const GlobalAddressSDNode *GA) const override {
    return true;
  }
  MachineBasicBlock *
  EmitInstrWithCustomInserter(MachineInstr &MI,
                              MachineBasicBlock *MBB) const override;
  void finalizeLowering(MachineFunction &MF) const override;
  SDValue LowerOperation(SDValue Op, SelectionDAG &DAG) const override;
  SDValue LowerFormalArguments(SDValue Chain, CallingConv::ID CallConv,
                               bool IsVarArg,
                               const SmallVectorImpl<ISD::InputArg> &Ins,
                               const SDLoc &DL, SelectionDAG &DAG,
                               SmallVectorImpl<SDValue> &InVals) const override;
  void HandleByVal(CCState *State, unsigned &Size,
                   Align Alignment) const override;
  bool allowsMisalignedMemoryAccesses(EVT VT, unsigned AddrSpace,
                                      Align Alignment,
                                      MachineMemOperand::Flags Flags,
                                      unsigned *Fast) const override;
  bool CanLowerReturn(CallingConv::ID CallConv, MachineFunction &MF,
                      bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      LLVMContext &Context, const Type *RetTy) const override;
  SDValue LowerCall(CallLoweringInfo &CLI,
                    SmallVectorImpl<SDValue> &InVals) const override;
  SDValue LowerReturn(SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
                      SelectionDAG &DAG) const override;
};

class I8086Subtarget final : public I8086GenSubtargetInfo {
  I8086RegisterInfo RI;
  I8086InstrInfo II;
  I8086FrameLowering FL;
  SelectionDAGTargetInfo SDAGInfo;
  I8086TargetLowering TL;

public:
  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU, StringRef FS);
  I8086Subtarget(const Triple &TT, StringRef CPU, StringRef FS,
                 const TargetMachine &TM);
  const I8086RegisterInfo *getRegisterInfo() const override { return &RI; }
  const I8086InstrInfo *getInstrInfo() const override { return &II; }
  const I8086FrameLowering *getFrameLowering() const override { return &FL; }
  const SelectionDAGTargetInfo *getSelectionDAGInfo() const override {
    return &SDAGInfo;
  }
  const I8086TargetLowering *getTargetLowering() const override { return &TL; }
};
} // namespace llvm
#endif
