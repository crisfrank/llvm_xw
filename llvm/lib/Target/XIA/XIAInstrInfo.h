//===-- XIAInstrInfo.h - XIA instruction information --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_XIA_XIAINSTRINFO_H
#define LLVM_LIB_TARGET_XIA_XIAINSTRINFO_H

#include "XIARegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "XIAGenInstrInfo.inc"

namespace llvm {

class XIASubtarget;

class XIAInstrInfo : public XIAGenInstrInfo {
  XIARegisterInfo RI;

public:
  explicit XIAInstrInfo(const XIASubtarget &STI);

  const XIARegisterInfo &getRegisterInfo() const { return RI; }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_XIA_XIAINSTRINFO_H
