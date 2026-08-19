//===-- XIAMCTargetDesc.h - XIA Target Descriptions ------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides XIA-specific target descriptions.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_XIA_MCTARGETDESC_XIAMCTARGETDESC_H
#define LLVM_LIB_TARGET_XIA_MCTARGETDESC_XIAMCTARGETDESC_H

// Define symbolic names for XIA registers.
#define GET_REGINFO_ENUM
#include "XIAGenRegisterInfo.inc"

// Define symbolic names and MC helpers for XIA instructions.
#define GET_INSTRINFO_ENUM
#define GET_INSTRINFO_MC_HELPER_DECLS
#include "XIAGenInstrInfo.inc"

// Define symbolic names for XIA subtarget features and processors.
#define GET_SUBTARGETINFO_ENUM
#include "XIAGenSubtargetInfo.inc"

#endif // LLVM_LIB_TARGET_XIA_MCTARGETDESC_XIAMCTARGETDESC_H
