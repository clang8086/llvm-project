//===-- I8086TargetMachine.cpp - Intel 8086 code generation ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "I8086Subtarget.h"
#include "TargetInfo/I8086TargetInfo.h"
#include "llvm/CodeGen/AsmPrinterAnalysis.h"
#include "llvm/CodeGen/BranchRelaxation.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/CodeGenPassBuilder.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

namespace {
class I8086TargetMachine final : public CodeGenTargetMachineImpl {
  std::unique_ptr<TargetLoweringObjectFile> TLOF;
  I8086Subtarget Subtarget;

public:
  I8086TargetMachine(const Target &T, const Triple &TT, StringRef CPU,
                     StringRef FS, const TargetOptions &Options,
                     std::optional<Reloc::Model> RM,
                     std::optional<CodeModel::Model> CM, CodeGenOptLevel OL,
                     bool JIT)
      : CodeGenTargetMachineImpl(T, TT.computeDataLayout(), TT, CPU, FS,
                                 Options, RM.value_or(Reloc::Static),
                                 getEffectiveCodeModel(CM, CodeModel::Small),
                                 OL),
        TLOF(std::make_unique<TargetLoweringObjectFileELF>()),
        Subtarget(TT, CPU, FS, *this) {
    initAsmInfo();
  }

  const I8086Subtarget *getSubtargetImpl(const Function &F) const override {
    return &Subtarget;
  }

  TargetLoweringObjectFile *getObjFileLowering() const override {
    return TLOF.get();
  }

  MachineFunctionInfo *
  createMachineFunctionInfo(BumpPtrAllocator &Allocator, const Function &F,
                            const TargetSubtargetInfo *STI) const override {
    return MachineFunctionInfo::create<I8086MachineFunctionInfo>(Allocator, F,
                                                                 STI);
  }
  TargetPassConfig *createPassConfig(PassManagerBase &PM) override;
  Error buildCodeGenPipeline(ModulePassManager &MPM, ModuleAnalysisManager &MAM,
                             raw_pwrite_stream &Out, raw_pwrite_stream *DwoOut,
                             CodeGenFileType FileType,
                             const CGPassBuilderOption &Opt, MCContext &Ctx,
                             PassInstrumentationCallbacks *PIC) override;
};

class I8086DAGToDAGISel final : public SelectionDAGISel {
public:
  using SelectionDAGISel::SelectionDAGISel;

  bool SelectInlineAsmMemoryOperand(const SDValue &Op,
                                    InlineAsm::ConstraintCode Constraint,
                                    std::vector<SDValue> &OutOps) override {
    if (Constraint != InlineAsm::ConstraintCode::m &&
        Constraint != InlineAsm::ConstraintCode::o)
      return true;
    SDLoc DL(Op);
    SDValue Slot;
    if (selectStackSlot(Op, Slot) && !usesClobberedFrameBase(Op)) {
      OutOps.push_back(Slot);
      OutOps.push_back(CurDAG->getTargetConstant(0, DL, MVT::i16));
      return false;
    }
    SDValue RC = CurDAG->getTargetConstant(I8086::AddrRegsRegClassID, DL,
                                          MVT::i16);
    OutOps.emplace_back(CurDAG->getMachineNode(TargetOpcode::COPY_TO_REGCLASS,
                                              DL, MVT::i16, Op, RC), 0);
    return false;
  }
  // An asm can overwrite a frame base before accessing its memory operand.
  // In that case materialize the address in a separate register.
  bool usesClobberedFrameBase(SDValue Addr) const {
    const MachineFunction &MF = CurDAG->getMachineFunction();
    const auto &MFI = MF.getFrameInfo();
    int FI = cast<FrameIndexSDNode>(Addr)->getIndex();
    bool Aligned = !MFI.isFixedObjectIndex(FI) &&
                   MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF);
    unsigned Base = Aligned ? I8086::DI : I8086::BP;
    for (const SDUse &Use : Addr.getNode()->uses()) {
      const SDNode *User = Use.getUser();
      if (User->getOpcode() != ISD::INLINEASM &&
          User->getOpcode() != ISD::INLINEASM_BR)
        continue;
      for (SDValue Operand : User->op_values())
        if (auto *Reg = dyn_cast<RegisterSDNode>(Operand))
          if (Reg->getReg() == Base)
            return true;
    }
    return false;
  }

  bool selectStackSlot(SDValue Addr, SDValue &Slot) {
    auto *FI = dyn_cast<FrameIndexSDNode>(Addr);
    if (!FI)
      return false;
    Slot = CurDAG->getTargetFrameIndex(FI->getIndex(), MVT::i16);
    return true;
  }
  void selectMulDiv(SDNode *N, unsigned ByteOpcode, unsigned WordOpcode);
  void Select(SDNode *N) override {
    if (N->isMachineOpcode()) {
      N->setNodeId(-1);
      return;
    }
    switch (N->getOpcode()) {
    case I8086ISD::BR_CC: {
      unsigned Opc = N->getConstantOperandVal(2);
      CurDAG->SelectNodeTo(N, Opc, MVT::Other, N->getOperand(1),
                           N->getOperand(0), N->getOperand(3));
      return;
    }
    case ISD::FrameIndex: {
      int FI = cast<FrameIndexSDNode>(N)->getIndex();
      SDValue Slot = CurDAG->getTargetFrameIndex(FI, MVT::i16);
      CurDAG->SelectNodeTo(N, I8086::LEA, MVT::i16, Slot);
      return;
    }
    case ISD::JumpTable: {
      SDValue Table = CurDAG->getTargetJumpTable(
          cast<JumpTableSDNode>(N)->getIndex(), MVT::i16);
      CurDAG->SelectNodeTo(N, I8086::MOVri16, MVT::i16, Table);
      return;
    }
    case ISD::ConstantPool: {
      auto *CP = cast<ConstantPoolSDNode>(N);
      SDValue Addr = CurDAG->getTargetConstantPool(
          CP->getConstVal(), MVT::i16, CP->getAlign(), CP->getOffset());
      CurDAG->SelectNodeTo(N, I8086::MOVri16, MVT::i16, Addr);
      return;
    }
    case ISD::BlockAddress: {
      auto *BA = cast<BlockAddressSDNode>(N);
      SDValue Addr = CurDAG->getTargetBlockAddress(BA->getBlockAddress(),
                                                   MVT::i16, BA->getOffset());
      CurDAG->SelectNodeTo(N, I8086::MOVri16, MVT::i16, Addr);
      return;
    }
    case ISD::GlobalAddress: {
      auto *GA = cast<GlobalAddressSDNode>(N);
      SDLoc DL(N);
      SDValue Addr = CurDAG->getTargetGlobalAddress(GA->getGlobal(), DL,
                                                    MVT::i16, GA->getOffset());
      CurDAG->SelectNodeTo(N, I8086::MOVri16, MVT::i16, Addr);
      return;
    }
    case ISD::UMUL_LOHI:
      return selectMulDiv(N, I8086::MULb, I8086::MULw);
    case ISD::SMUL_LOHI:
      return selectMulDiv(N, I8086::IMULb, I8086::IMULw);
    case ISD::UDIVREM:
      return selectMulDiv(N, I8086::DIVb, I8086::DIVw);
    case I8086ISD::SDIVREM:
      return selectMulDiv(N, I8086::IDIVb, I8086::IDIVw);
    default:
      SelectCode(N);
    }
  }

#include "I8086GenDAGISel.inc"
};

void I8086DAGToDAGISel::selectMulDiv(SDNode *N, unsigned ByteOpcode,
                                     unsigned WordOpcode) {
  SDLoc DL(N);
  EVT VT = N->getValueType(0);
  bool IsByte = VT == MVT::i8;
  Register Low = IsByte ? I8086::AL : I8086::AX;
  Register High = IsByte ? I8086::AH : I8086::DX;
  SDValue Entry = CurDAG->getEntryNode();
  SDValue Dividend = N->getOperand(0);
  bool ByteDiv = IsByte && N->getOpcode() == ISD::UDIVREM;
  if (ByteDiv) {
    // DIV reads all of AX. Separate partial copies can lose the low byte
    // when the dividend was allocated to AH.
    SDValue Zero(CurDAG->getMachineNode(
                     I8086::MOVri16, DL, MVT::i16,
                     CurDAG->getTargetConstant(0, DL, MVT::i16)), 0);
    Dividend = CurDAG->getTargetInsertSubreg(I8086::sub_lo, DL, MVT::i16,
                                            Zero, Dividend);
  }
  Register Input = ByteDiv ? Register(I8086::AX) : Low;
  SDValue Glue = CurDAG->getCopyToReg(Entry, DL, Input, Dividend, SDValue())
                     .getValue(1);
  if (N->getOpcode() == I8086ISD::SDIVREM) {
    Glue = SDValue(CurDAG->getMachineNode(I8086::CWD, DL, MVT::Glue, Glue), 0);
  } else if (N->getOpcode() == ISD::UDIVREM && !IsByte) {
    SDValue Zero(CurDAG->getMachineNode(I8086::MOVri16, DL, VT,
                                        CurDAG->getTargetConstant(0, DL, VT)),
                 0);
    Glue = CurDAG->getCopyToReg(Entry, DL, High, Zero, Glue).getValue(1);
  }

  unsigned Opcode = IsByte ? ByteOpcode : WordOpcode;
  Glue = SDValue(
      CurDAG->getMachineNode(Opcode, DL, MVT::Glue, N->getOperand(1), Glue), 0);
  for (unsigned I = 0; I != 2; ++I) {
    if (N->hasAnyUseOfValue(I)) {
      SDValue Result =
          CurDAG->getCopyFromReg(Entry, DL, I ? High : Low, VT, Glue);
      Glue = Result.getValue(2);
      ReplaceUses(SDValue(N, I), Result);
    }
  }
  CurDAG->RemoveDeadNode(N);
}

class I8086DAGToDAGISelLegacy final : public SelectionDAGISelLegacy {
public:
  static char ID;
  I8086DAGToDAGISelLegacy(I8086TargetMachine &TM, CodeGenOptLevel OL)
      : SelectionDAGISelLegacy(ID,
                               std::make_unique<I8086DAGToDAGISel>(TM, OL)) {}
};

class I8086PassConfig final : public TargetPassConfig {
public:
  using TargetPassConfig::TargetPassConfig;
  void addPreEmitPass() override { addPass(&BranchRelaxationPassID); }
  bool addInstSelector() override {
    addPass(new I8086DAGToDAGISelLegacy(getTM<I8086TargetMachine>(),
                                        getOptLevel()));
    return false;
  }
};

TargetPassConfig *I8086TargetMachine::createPassConfig(PassManagerBase &PM) {
  return new I8086PassConfig(*this, PM);
}

struct I8086AsmPrinterBeginPass
    : RequiredPassInfoMixin<I8086AsmPrinterBeginPass> {
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &MAM) {
    AsmPrinter &Printer = MAM.getResult<AsmPrinterAnalysis>(M).getPrinter();
    setupModuleAsmPrinter(M, MAM, Printer);
    Printer.doInitialization(M);
    return PreservedAnalyses::all();
  }
};

struct I8086AsmPrinterPass : RequiredPassInfoMixin<I8086AsmPrinterPass> {
  PreservedAnalyses run(MachineFunction &MF,
                        MachineFunctionAnalysisManager &MFAM) {
    AsmPrinter &Printer =
        MFAM.getResult<ModuleAnalysisManagerMachineFunctionProxy>(MF)
            .getCachedResult<AsmPrinterAnalysis>(*MF.getFunction().getParent())
            ->getPrinter();
    setupMachineFunctionAsmPrinter(MFAM, MF, Printer);
    Printer.runOnMachineFunction(MF);
    return PreservedAnalyses::all();
  }
};

struct I8086AsmPrinterEndPass : RequiredPassInfoMixin<I8086AsmPrinterEndPass> {
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &MAM) {
    AsmPrinter &Printer = MAM.getResult<AsmPrinterAnalysis>(M).getPrinter();
    setupModuleAsmPrinter(M, MAM, Printer);
    Printer.doFinalization(M);
    return PreservedAnalyses::all();
  }
};

struct I8086ISelPass : SelectionDAGISelPass {
  I8086ISelPass(I8086TargetMachine &TM, CodeGenOptLevel OL)
      : SelectionDAGISelPass(std::make_unique<I8086DAGToDAGISel>(TM, OL)) {}
};

class I8086CodeGenPassBuilder final
    : public CodeGenPassBuilder<I8086CodeGenPassBuilder, I8086TargetMachine> {
public:
  using CodeGenPassBuilder::CodeGenPassBuilder;
  Error addInstSelector(PassManagerWrapper &PMW) const {
    addMachineFunctionPass(I8086ISelPass(TM, getOptLevel()), PMW);
    return Error::success();
  }
  void addPreEmitPass(PassManagerWrapper &PMW) const {
    addMachineFunctionPass(BranchRelaxationPass(), PMW);
  }
  void addAsmPrinterBegin(PassManagerWrapper &PMW) const {
    addModulePass(I8086AsmPrinterBeginPass(), PMW, /*Force=*/true);
  }
  void addAsmPrinter(PassManagerWrapper &PMW) const {
    addMachineFunctionPass(I8086AsmPrinterPass(), PMW);
  }
  void addAsmPrinterEnd(PassManagerWrapper &PMW) const {
    addModulePass(I8086AsmPrinterEndPass(), PMW);
  }
};

Error I8086TargetMachine::buildCodeGenPipeline(
    ModulePassManager &MPM, ModuleAnalysisManager &MAM, raw_pwrite_stream &Out,
    raw_pwrite_stream *DwoOut, CodeGenFileType FileType,
    const CGPassBuilderOption &Opt, MCContext &Ctx,
    PassInstrumentationCallbacks *PIC) {
  I8086CodeGenPassBuilder Builder(*this, Opt, PIC);
  return Builder.buildPipeline(MPM, MAM, Out, DwoOut, FileType, Ctx);
}
} // namespace

char I8086DAGToDAGISelLegacy::ID = 0;

namespace llvm {
void initializeI8086DAGToDAGISelLegacyPass(PassRegistry &);
}

INITIALIZE_PASS(I8086DAGToDAGISelLegacy, "i8086-isel",
                "I8086 DAG->DAG Pattern Instruction Selection", false, false)

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeI8086Target() {
  RegisterTargetMachine<I8086TargetMachine> X(getTheI8086Target());
  initializeI8086DAGToDAGISelLegacyPass(*PassRegistry::getPassRegistry());
}
