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
#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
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

  void Select(SDNode *N) override {
    if (N->isMachineOpcode()) {
      N->setNodeId(-1);
      return;
    }
    SelectCode(N);
  }

#include "I8086GenDAGISel.inc"
};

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
