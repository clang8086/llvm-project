//===-- I8086Subtarget.cpp - Intel 8086 code generation -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Subtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define GET_REGINFO_TARGET_DESC
#include "I8086GenRegisterInfo.inc"
#define GET_INSTRINFO_CTOR_DTOR
#include "I8086GenInstrInfo.inc"
#define DEBUG_TYPE "i8086-subtarget"
#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "I8086GenSubtargetInfo.inc"

I8086RegisterInfo::I8086RegisterInfo() : I8086GenRegisterInfo(0) {}

const MCPhysReg *
I8086RegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  static const MCPhysReg None[] = {0};
  return None;
}

BitVector I8086RegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  for (MCRegister Reg : {I8086::SP, I8086::ES, I8086::CS, I8086::SS, I8086::DS})
    Reserved.set(Reg);
  return Reserved;
}

const TargetRegisterClass *
I8086RegisterInfo::getPointerRegClass(unsigned Kind) const {
  return &I8086::GR16RegClass;
}

bool I8086RegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                            int SPAdj, unsigned FIOperandNum,
                                            RegScavenger *RS) const {
  report_fatal_error("I8086 frame indices are not supported");
}

Register I8086RegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  return I8086::SP;
}

I8086InstrInfo::I8086InstrInfo(const TargetSubtargetInfo &STI,
                               const I8086RegisterInfo &RI)
    : I8086GenInstrInfo(STI, RI) {}

void I8086InstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator I,
                                 const DebugLoc &DL, Register DestReg,
                                 Register SrcReg, bool KillSrc,
                                 bool RenamableDest, bool RenamableSrc) const {
  if (!I8086::GR16RegClass.contains(DestReg, SrcReg))
    report_fatal_error("I8086 only supports 16-bit register copies");
  BuildMI(MBB, I, DL, get(I8086::MOVrr16), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc));
}

I8086FrameLowering::I8086FrameLowering()
    : TargetFrameLowering(StackGrowsDown, Align(2), -2) {}

void I8086FrameLowering::emitPrologue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  if (MF.getFrameInfo().getStackSize() ||
      MF.getFrameInfo().hasVarSizedObjects())
    report_fatal_error("I8086 stack frames are not supported");
}

I8086Subtarget::I8086Subtarget(const Triple &TT, StringRef CPU, StringRef FS,
                               const TargetMachine &TM)
    : I8086GenSubtargetInfo(TT, CPU, CPU, FS), II(*this, RI), TL(TM, *this) {
  ParseSubtargetFeatures(CPU, CPU, FS);
}
