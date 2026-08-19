//===-- XIASubtarget.h - XIA subtarget information ----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_XIA_XIASUBTARGET_H
#define LLVM_LIB_TARGET_XIA_XIASUBTARGET_H

#include "XIAFrameLowering.h"
#include "XIAISelLowering.h"
#include "XIAInstrInfo.h"
#include "XIASelectionDAGInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"

#define GET_SUBTARGETINFO_HEADER
#include "XIAGenSubtargetInfo.inc"

namespace llvm {

class XIATargetMachine;

class XIASubtarget : public XIAGenSubtargetInfo {
  XIAInstrInfo InstrInfo;
  XIAFrameLowering FrameLowering;
  XIATargetLowering TLInfo;
  XIASelectionDAGInfo TSInfo;

  XIASubtarget &initializeSubtargetDependencies(StringRef CPU, StringRef FS);

public:
  XIASubtarget(const Triple &TT, StringRef CPU, StringRef FS,
               const XIATargetMachine &TM);

  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU, StringRef FS);

  const XIAInstrInfo *getInstrInfo() const override { return &InstrInfo; }

  const XIAFrameLowering *getFrameLowering() const override {
    return &FrameLowering;
  }

  const XIARegisterInfo *getRegisterInfo() const override {
    return &InstrInfo.getRegisterInfo();
  }

  const XIATargetLowering *getTargetLowering() const override {
    return &TLInfo;
  }

  const XIASelectionDAGInfo *getSelectionDAGInfo() const override {
    return &TSInfo;
  }

  bool enableMachineScheduler() const override { return false; }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_XIA_XIASUBTARGET_H
