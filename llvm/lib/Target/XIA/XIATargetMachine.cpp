//===-- XIATargetMachine.cpp - XIA target machine -----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIATargetMachine.h"
#include "TargetInfo/XIATargetInfo.h"
#include "XIA.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeXIATarget() {
  RegisterTargetMachine<XIATargetMachine> X(getTheXIATarget());

  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeXIAAsmPrinterPass(PR);
  initializeXIADAGToDAGISelLegacyPass(PR);
}

static Reloc::Model getEffectiveRelocModel(std::optional<Reloc::Model> RM) {
  return RM.value_or(Reloc::Static);
}

XIATargetMachine::XIATargetMachine(const Target &T, const Triple &TT,
                                   StringRef CPU, StringRef FS,
                                   const TargetOptions &Options,
                                   std::optional<Reloc::Model> RM,
                                   std::optional<CodeModel::Model> CM,
                                   CodeGenOptLevel OptLevel, bool)
    : CodeGenTargetMachineImpl(T, TT.computeDataLayout(), TT, CPU, FS, Options,
                               getEffectiveRelocModel(RM),
                               getEffectiveCodeModel(CM, CodeModel::Small),
                               OptLevel),
      Subtarget(TT, CPU, FS, *this),
      TLOF(std::make_unique<TargetLoweringObjectFileELF>()) {
  initAsmInfo();
}

namespace {

class XIAPassConfig final : public TargetPassConfig {
public:
  XIAPassConfig(XIATargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {}

  XIATargetMachine &getXIATargetMachine() const {
    return getTM<XIATargetMachine>();
  }

  bool addInstSelector() override {
    addPass(createXIAISelDag(getXIATargetMachine()));
    return false;
  }
};

} // namespace

TargetPassConfig *XIATargetMachine::createPassConfig(PassManagerBase &PM) {
  return new XIAPassConfig(*this, PM);
}
