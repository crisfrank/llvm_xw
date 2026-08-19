//===-- XIAFrameLowering.cpp - XIA frame lowering -----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIAFrameLowering.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

static void requireEmptyFrame(const MachineFunction &MF) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  if (MFI.getStackSize() != 0 || MFI.hasStackObjects() || MFI.adjustsStack())
    report_fatal_error("XIA v0 does not support stack frames");
}

void XIAFrameLowering::emitPrologue(MachineFunction &MF,
                                    MachineBasicBlock &) const {
  requireEmptyFrame(MF);
}

void XIAFrameLowering::emitEpilogue(MachineFunction &MF,
                                    MachineBasicBlock &) const {
  requireEmptyFrame(MF);
}
