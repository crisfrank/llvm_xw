//===-- XIASubtarget.cpp - XIA subtarget information --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIASubtarget.h"
#include "XIATargetMachine.h"

#define DEBUG_TYPE "xia-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "XIAGenSubtargetInfo.inc"

using namespace llvm;

XIASubtarget &XIASubtarget::initializeSubtargetDependencies(StringRef CPU,
                                                            StringRef FS) {
  std::string CPUName = CPU.empty() ? "generic" : CPU.str();
  ParseSubtargetFeatures(CPUName, CPUName, FS);
  return *this;
}

XIASubtarget::XIASubtarget(const Triple &TT, StringRef CPU, StringRef FS,
                           const XIATargetMachine &TM)
    : XIAGenSubtargetInfo(TT, CPU, /*TuneCPU=*/CPU, FS),
      InstrInfo(initializeSubtargetDependencies(CPU, FS)), FrameLowering(),
      TLInfo(TM, *this), TSInfo() {}
