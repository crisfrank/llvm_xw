//===-- XIAMCTargetDesc.cpp - XIA Target Descriptions --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file registers the MC-layer pieces needed to emit textual XIA
// assembly. Object emission is intentionally not registered yet.
//
//===----------------------------------------------------------------------===//

#include "XIAMCTargetDesc.h"
#include "TargetInfo/XIATargetInfo.h"
#include "XIAInstPrinter.h"
#include "XIAMCAsmInfo.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/TargetParser/Triple.h"

#define GET_INSTRINFO_MC_DESC
#define ENABLE_INSTR_PREDICATE_VERIFIER
#include "XIAGenInstrInfo.inc"

#define GET_REGINFO_MC_DESC
#include "XIAGenRegisterInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "XIAGenSubtargetInfo.inc"

using namespace llvm;

static MCInstrInfo *createXIAMCInstrInfo() {
  auto *Info = new MCInstrInfo();
  InitXIAMCInstrInfo(Info);
  return Info;
}

static MCRegisterInfo *createXIAMCRegisterInfo(const Triple &TT) {
  auto *Info = new MCRegisterInfo();
  InitXIAMCRegisterInfo(Info, /*RAReg=*/0);
  return Info;
}

static MCSubtargetInfo *
createXIAMCSubtargetInfo(const Triple &TT, StringRef CPU, StringRef Features) {
  if (CPU.empty())
    CPU = "generic";
  return createXIAMCSubtargetInfoImpl(TT, CPU, /*TuneCPU=*/CPU, Features);
}

static MCInstPrinter *createXIAMCInstPrinter(const Triple &TT,
                                             unsigned SyntaxVariant,
                                             const MCAsmInfo &MAI,
                                             const MCInstrInfo &MII,
                                             const MCRegisterInfo &MRI) {
  if (SyntaxVariant != 0)
    return nullptr;
  return new XIAInstPrinter(MAI, MII, MRI);
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeXIATargetMC() {
  Target &T = getTheXIATarget();

  RegisterMCAsmInfo<XIAMCAsmInfo> RegisterAsmInfo(T);
  TargetRegistry::RegisterMCInstrInfo(T, createXIAMCInstrInfo);
  TargetRegistry::RegisterMCRegInfo(T, createXIAMCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createXIAMCSubtargetInfo);
  TargetRegistry::RegisterMCInstPrinter(T, createXIAMCInstPrinter);
}
