//===-- XIARegisterInfo.cpp - XIA register information ------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIARegisterInfo.h"
#include "MCTargetDesc/XIAMCTargetDesc.h"
#include "XIAFrameLowering.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/Support/ErrorHandling.h"

#define GET_REGINFO_TARGET_DESC
#include "XIAGenRegisterInfo.inc"

using namespace llvm;

XIARegisterInfo::XIARegisterInfo()
    : XIAGenRegisterInfo(/*ReturnAddressRegister=*/0) {}

const MCPhysReg *
XIARegisterInfo::getCalleeSavedRegs(const MachineFunction *) const {
  return CSR_XIA_SaveList;
}

const uint32_t *XIARegisterInfo::getCallPreservedMask(const MachineFunction &,
                                                      CallingConv::ID) const {
  return CSR_XIA_RegMask;
}

BitVector XIARegisterInfo::getReservedRegs(const MachineFunction &) const {
  BitVector Reserved(getNumRegs());
  Reserved.set(XIA::SP);
  return Reserved;
}

bool XIARegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator, int,
                                          unsigned, RegScavenger *) const {
  report_fatal_error("XIA v0 does not support stack frames");
}

Register XIARegisterInfo::getFrameRegister(const MachineFunction &) const {
  return XIA::SP;
}
