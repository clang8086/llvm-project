//===-- I8086Subtarget.cpp - Intel 8086 code generation -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Subtarget.h"
#include "MCTargetDesc/I8086Codec.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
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
  // BP is handled by the prologue. Reserved segment registers aren't allocated.
  static const MCPhysReg Saved[] = {I8086::SI, I8086::DI, 0};
  // The realigned prologue saves DI separately, like BP.
  static const MCPhysReg RealignedSaved[] = {I8086::SI, 0};
  return MF && hasStackRealignment(*MF) ? RealignedSaved : Saved;
}

const uint32_t *
I8086RegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                        CallingConv::ID CC) const {
  return CSR_I8086_RegMask;
}

BitVector I8086RegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  for (MCRegister Reg : {I8086::FLAGS, I8086::CF, I8086::SP, I8086::BP,
                         I8086::ES, I8086::CS, I8086::SS, I8086::DS})
    Reserved.set(Reg);
  // DI anchors the aligned locals while SP moves for calls and VLAs.
  if (hasStackRealignment(MF))
    Reserved.set(I8086::DI);
  return Reserved;
}

const TargetRegisterClass *
I8086RegisterInfo::getPointerRegClass(unsigned Kind) const {
  return &I8086::AddrRegsRegClass;
}

bool I8086RegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                            int SPAdj, unsigned FIOperandNum,
                                            RegScavenger *RS) const {
  MachineFunction &MF = *II->getParent()->getParent();
  MachineOperand &MO = II->getOperand(FIOperandNum);
  Register Base;
  int64_t Offset = MF.getSubtarget()
                       .getFrameLowering()
                       ->getFrameIndexReference(MF, MO.getIndex(), Base)
                       .getFixed();
  if (!isInt<16>(Offset))
    report_fatal_error("I8086 stack slot offset out of range");
  if (II->isInlineAsm()) {
    // The memory group contains the frame index and a displacement.
    MO.ChangeToRegister(Base, false);
    II->getOperand(FIOperandNum + 1).setImm(Offset);
    return false;
  }
  MO.ChangeToImmediate(Offset);
  // LEA and the spill/reload pseudos have one implicit frame base.
  II->implicit_operands().begin()->setReg(Base);
  return false;
}

bool I8086RegisterInfo::shouldCoalesce(
    MachineInstr *MI, const TargetRegisterClass *SrcRC, unsigned SubReg,
    const TargetRegisterClass *DstRC, unsigned DstSubReg,
    const TargetRegisterClass *NewRC, LiveIntervals &LIS) const {
  // A byte or address use can narrow the class to a set entirely
  // clobbered by the asm. Keep the copy that separates these uses.
  const auto &MRI = MI->getMF()->getRegInfo();
  for (const auto &MO : MI->operands()) {
    if (!MO.isReg() || !MO.getReg().isVirtual())
      continue;
    Register Reg = MO.getReg();
    if (MRI.getRegClass(Reg)->getNumRegs() <= NewRC->getNumRegs())
      continue;
    for (const MachineInstr &Use : MRI.reg_nodbg_instructions(Reg))
      if (Use.isInlineAsm())
        return false;
  }
  return true;
}

Register I8086RegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  return MF.getSubtarget().getFrameLowering()->hasFP(MF) ? I8086::BP
                                                         : I8086::SP;
}

I8086InstrInfo::I8086InstrInfo(const TargetSubtargetInfo &STI,
                               const I8086RegisterInfo &RI)
    : I8086GenInstrInfo(STI, RI, I8086::ADJCALLSTACKDOWN,
                        I8086::ADJCALLSTACKUP) {}

bool I8086InstrInfo::isBranchOffsetInRange(unsigned Opcode,
                                           int64_t Offset) const {
  // The displacement is relative to the instruction following the Jcc.
  return Opcode == I8086::JMP || isInt<8>(Offset - 2);
}

MachineBasicBlock *
I8086InstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  return MI.getOperand(0).getMBB();
}

bool I8086InstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                   MachineBasicBlock *&TBB,
                                   MachineBasicBlock *&FBB,
                                   SmallVectorImpl<MachineOperand> &Cond,
                                   bool AllowModify) const {
  auto I = MBB.getFirstTerminator();
  if (I == MBB.end())
    return false;
  if (I->isConditionalBranch()) {
    TBB = getBranchDestBlock(*I);
    Cond.push_back(MachineOperand::CreateImm(I->getOpcode()));
    I = std::next(I);
    while (I != MBB.end() && I->isDebugInstr())
      ++I;
    if (I == MBB.end())
      return false;
  }
  if (!I->isUnconditionalBranch() || I->isIndirectBranch() ||
      I != MBB.getLastNonDebugInstr())
    return true;
  MachineBasicBlock *Dest = getBranchDestBlock(*I);
  if (AllowModify && MBB.isLayoutSuccessor(Dest))
    I->eraseFromParent();
  else if (Cond.empty())
    TBB = Dest;
  else
    FBB = Dest;
  return false;
}

unsigned I8086InstrInfo::insertBranch(
    MachineBasicBlock &MBB, MachineBasicBlock *TBB, MachineBasicBlock *FBB,
    ArrayRef<MachineOperand> Cond, const DebugLoc &DL, int *BytesAdded) const {
  assert(TBB && Cond.size() <= 1 && "Invalid branch");
  unsigned Opc = Cond.empty() ? I8086::JMP : Cond[0].getImm();
  BuildMI(&MBB, DL, get(Opc)).addMBB(TBB);
  if (FBB)
    BuildMI(&MBB, DL, get(I8086::JMP)).addMBB(FBB);
  if (BytesAdded)
    *BytesAdded = (Cond.empty() ? 3 : 2) + (FBB ? 3 : 0);
  return FBB ? 2 : 1;
}

unsigned I8086InstrInfo::removeBranch(MachineBasicBlock &MBB,
                                      int *BytesRemoved) const {
  unsigned Count = 0;
  if (BytesRemoved)
    *BytesRemoved = 0;
  while (!MBB.empty()) {
    auto I = MBB.getLastNonDebugInstr();
    if (I == MBB.end() || !I->isBranch() || I->isIndirectBranch())
      break;
    if (BytesRemoved)
      *BytesRemoved += getInstSizeInBytes(*I);
    I->eraseFromParent();
    ++Count;
  }
  return Count;
}

bool I8086InstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  // Each pair of 8086 conditional jump encodings differs in the low bit.
  unsigned Opposite = I8086::lookupForm(Cond[0].getImm())->Byte ^ 1;
  for (const I8086::Form &F : I8086::forms()) {
    if (F.Byte == Opposite && F.A == I8086::Rel8) {
      Cond[0].setImm(F.ID);
      return false;
    }
  }
  return true;
}

void I8086InstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator I,
                                 const DebugLoc &DL, Register DestReg,
                                 Register SrcReg, bool KillSrc,
                                 bool RenamableDest, bool RenamableSrc) const {
  bool IsByte = I8086::GR8RegClass.contains(DestReg, SrcReg);
  assert((IsByte || I8086::GR16RegClass.contains(DestReg, SrcReg)) &&
         "Invalid register copy");
  unsigned Opc = IsByte ? I8086::MOVrr8 : I8086::MOVrr16;
  BuildMI(MBB, I, DL, get(Opc), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc));
}

static MachineMemOperand *getStackMemOperand(MachineFunction &MF, int FI,
                                             MachineMemOperand::Flags Flags) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.getMachineMemOperand(MachinePointerInfo::getFixedStack(MF, FI),
                                 Flags, MFI.getObjectSize(FI),
                                 MFI.getObjectAlign(FI));
}

void I8086InstrInfo::storeRegToStackSlot(MachineBasicBlock &MBB,
                                         MachineBasicBlock::iterator I,
                                         Register SrcReg, bool IsKill, int FI,
                                         const TargetRegisterClass *RC,
                                         Register VReg,
                                         MachineInstr::MIFlag Flags) const {
  unsigned Opc =
      I8086::GR8RegClass.hasSubClassEq(RC) ? I8086::Spill8 : I8086::Spill16;
  BuildMI(MBB, I, MBB.findDebugLoc(I), get(Opc))
      .addFrameIndex(FI)
      .addReg(SrcReg, getKillRegState(IsKill))
      .addMemOperand(
          getStackMemOperand(*MBB.getParent(), FI, MachineMemOperand::MOStore))
      .setMIFlag(Flags);
}

void I8086InstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                          MachineBasicBlock::iterator I,
                                          Register DestReg, int FI,
                                          const TargetRegisterClass *RC,
                                          Register VReg, unsigned SubReg,
                                          MachineInstr::MIFlag Flags) const {
  unsigned Opc =
      I8086::GR8RegClass.hasSubClassEq(RC) ? I8086::Reload8 : I8086::Reload16;
  BuildMI(MBB, I, MBB.findDebugLoc(I), get(Opc), DestReg)
      .addFrameIndex(FI)
      .addMemOperand(
          getStackMemOperand(*MBB.getParent(), FI, MachineMemOperand::MOLoad))
      .setMIFlag(Flags);
}

I8086FrameLowering::I8086FrameLowering()
    : TargetFrameLowering(StackGrowsDown, Align(2), -2, Align(2)) {}

bool I8086FrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MFI.hasStackObjects() || MFI.hasVarSizedObjects() ||
         MFI.isFrameAddressTaken() || MFI.isReturnAddressTaken() ||
         MFI.getFramePointerPolicy() == FramePointerKind::All ||
         (MFI.hasCalls() &&
          (MFI.getFramePointerPolicy() == FramePointerKind::NonLeaf ||
           MFI.getFramePointerPolicy() == FramePointerKind::NonLeafNoReserve));
}

StackOffset
I8086FrameLowering::getFrameIndexReference(const MachineFunction &MF, int FI,
                                           Register &FrameReg) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  // Fixed objects (incoming arguments) remain relative to the original BP.
  // DI points to the bottom of the aligned frame, below all local slots.
  if (!MFI.isFixedObjectIndex(FI) &&
      MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF)) {
    FrameReg = I8086::DI;
    return StackOffset::getFixed(MFI.getObjectOffset(FI) + MFI.getStackSize() -
                                 getOffsetOfLocalArea());
  }
  FrameReg = I8086::BP;
  return StackOffset::getFixed(MFI.getObjectOffset(FI) - getOffsetOfLocalArea());
}

MachineBasicBlock::iterator I8086FrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  // PUSH allocates the outgoing area. The caller releases it after the call.
  unsigned Size = I->getOperand(0).getImm();
  if (I->getOpcode() == I8086::ADJCALLSTACKUP && Size) {
    const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
    unsigned Opc = isInt<8>(Size) ? I8086::ADDmis : I8086::ADDmi16;
    BuildMI(MBB, I, I->getDebugLoc(), TII.get(Opc), I8086::SP)
        .addReg(I8086::SP)
        .addImm(Size);
  }
  return MBB.erase(I);
}

void I8086FrameLowering::processFunctionBeforeFrameIndicesReplaced(
    MachineFunction &MF, RegScavenger *RS) const {
  const auto &TRI = *MF.getSubtarget().getRegisterInfo();
  const auto &TII = *MF.getSubtarget().getInstrInfo();
  for (auto &MBB : MF)
    for (auto &MI : MBB) {
      if (!MI.isInlineAsm())
        continue;
      // Even a frameless leaf must preserve its caller's BP.
      bool SaveBP = MI.modifiesRegister(I8086::BP, &TRI);
      bool SaveDI = TRI.hasStackRealignment(MF) &&
                    MI.modifiesRegister(I8086::DI, &TRI);
      if (!SaveBP && !SaveDI)
        continue;

      // Neither frame base can be trusted after the asm. Keep both saves
      // on the stack, independently of the caller's saved registers.
      DebugLoc DL = MI.getDebugLoc();
      if (SaveBP)
        BuildMI(MBB, MI, DL, TII.get(I8086::PUSH)).addReg(I8086::BP);
      if (SaveDI)
        BuildMI(MBB, MI, DL, TII.get(I8086::PUSH)).addReg(I8086::DI);
      auto Restore = [&](MachineBasicBlock &BB, MachineBasicBlock::iterator I) {
        if (SaveDI)
          BuildMI(BB, I, DL, TII.get(I8086::POP), I8086::DI);
        if (SaveBP)
          BuildMI(BB, I, DL, TII.get(I8086::POP), I8086::BP);
      };
      // INLINEASM_BR can have spills before the next terminator. Restore
      // the fallthrough path before any such frame access.
      Restore(MBB, std::next(MI.getIterator()));
      if (MI.getOpcode() != TargetOpcode::INLINEASM_BR)
        continue;

      SmallVector<MachineBasicBlock *> Targets;
      for (const auto &MO : MI.operands())
        if (MO.isMBB() && !is_contained(Targets, MO.getMBB()))
          Targets.push_back(MO.getMBB());
      for (auto *Target : Targets) {
        auto *Edge = MF.CreateMachineBasicBlock();
        MF.push_back(Edge);
        Edge->setIsInlineAsmBrIndirectTarget();
        Edge->setLabelMustBeEmitted();
        for (auto LiveIn : Target->liveins())
          Edge->addLiveIn(LiveIn);
        // A normal branch may also reach this destination after the pops.
        bool Direct = MBB.isLayoutSuccessor(Target) && MBB.canFallThrough();
        for (const auto &Term : MBB.terminators())
          for (const auto &MO : Term.operands())
            Direct |= MO.isMBB() && MO.getMBB() == Target;
        for (auto &MO : MI.operands())
          if (MO.isMBB() && MO.getMBB() == Target)
            MO.setMBB(Edge);
        if (Direct)
          MBB.addSuccessorWithoutProb(Edge);
        else
          MBB.replaceSuccessor(Target, Edge);
        Edge->addSuccessor(Target);
        Restore(*Edge, Edge->end());
        BuildMI(Edge, DL, TII.get(I8086::JMP)).addMBB(Target);
      }
    }
}

void I8086FrameLowering::emitPrologue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  bool Realign = MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF);
  uint64_t Size = MFI.getStackSize();
  // PEI rounds the frame including the saved BP. For a realigned frame
  // that word is outside the aligned area, so include it in the allocation.
  if (Realign && Size)
    Size -= getOffsetOfLocalArea();
  if (Size > 32768)
    report_fatal_error("unsupported I8086 stack frame");
  if (!hasFP(MF))
    return;

  // BP points at the saved BP, just below the near return address.
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  auto I = MBB.begin();
  BuildMI(MBB, I, DebugLoc(), TII.get(I8086::PUSH))
      .addReg(I8086::BP)
      .setMIFlag(MachineInstr::FrameSetup);
  BuildMI(MBB, I, DebugLoc(), TII.get(I8086::MOVrr16), I8086::BP)
      .addReg(I8086::SP)
      .setMIFlag(MachineInstr::FrameSetup);
  if (Realign) {
    // Save the caller's DI at [bp-2] before discarding the alignment padding.
    BuildMI(MBB, I, DebugLoc(), TII.get(I8086::PUSH))
        .addReg(I8086::DI)
        .setMIFlag(MachineInstr::FrameSetup);
    int64_t Mask = -int64_t(MFI.getMaxAlign().value());
    BuildMI(MBB, I, DebugLoc(),
            TII.get(isInt<8>(Mask) ? I8086::ANDmis : I8086::ANDmi16), I8086::SP)
        .addReg(I8086::SP)
        .addImm(Mask)
        .setMIFlag(MachineInstr::FrameSetup);
  }
  if (Size)
    BuildMI(MBB, I, DebugLoc(),
            TII.get(isInt<8>(Size) ? I8086::SUBmis : I8086::SUBmi16), I8086::SP)
        .addReg(I8086::SP)
        .addImm(Size)
        .setMIFlag(MachineInstr::FrameSetup);
  if (Realign)
    BuildMI(MBB, I, DebugLoc(), TII.get(I8086::MOVrr16), I8086::DI)
        .addReg(I8086::SP)
        .setMIFlag(MachineInstr::FrameSetup);
}

void I8086FrameLowering::emitEpilogue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  if (!hasFP(MF))
    return;
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  auto I = MBB.getFirstTerminator();
  bool Realign = MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF);
  if (Realign)
    BuildMI(MBB, I, DebugLoc(), TII.get(I8086::Reload16), I8086::DI)
        .addImm(-2)
        .setMIFlag(MachineInstr::FrameDestroy);
  if (Realign || MF.getFrameInfo().getStackSize() ||
      MF.getFrameInfo().hasVarSizedObjects())
    BuildMI(MBB, I, DebugLoc(), TII.get(I8086::MOVrr16), I8086::SP)
        .addReg(I8086::BP)
        .setMIFlag(MachineInstr::FrameDestroy);
  BuildMI(MBB, I, DebugLoc(), TII.get(I8086::POP), I8086::BP)
      .setMIFlag(MachineInstr::FrameDestroy);
}

I8086Subtarget::I8086Subtarget(const Triple &TT, StringRef CPU, StringRef FS,
                               const TargetMachine &TM)
    : I8086GenSubtargetInfo(TT, CPU, CPU, FS), II(*this, RI), TL(TM, *this) {
  ParseSubtargetFeatures(CPU, CPU, FS);
}
