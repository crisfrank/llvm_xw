//===-- XIAAsmPrinter.cpp - XIA assembly printer ------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/XIAMCTargetDesc.h"
#include "TargetInfo/XIATargetInfo.h"
#include "XIA.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

namespace {

class XIAAsmPrinter final : public AsmPrinter {
public:
  static char ID;

  XIAAsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "XIA Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override {
    if (MI->getOpcode() != XIA::RET)
      report_fatal_error("XIA v0 assembly printer received an unsupported "
                         "machine instruction");

    MCInst OutMI;
    OutMI.setOpcode(MI->getOpcode());
    OutStreamer->emitInstruction(OutMI, getSubtargetInfo());
  }
};

} // namespace

char XIAAsmPrinter::ID = 0;

INITIALIZE_PASS(XIAAsmPrinter, "xia-asm-printer", "XIA Assembly Printer", false,
                false)

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeXIAAsmPrinter() {
  RegisterAsmPrinter<XIAAsmPrinter> X(getTheXIATarget());
}
