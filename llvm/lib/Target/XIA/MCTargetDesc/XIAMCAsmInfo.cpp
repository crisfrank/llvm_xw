//===-- XIAMCAsmInfo.cpp - XIA Assembly Properties -----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIAMCAsmInfo.h"
#include "llvm/MC/MCTargetOptions.h"
#include "llvm/TargetParser/Triple.h"

using namespace llvm;

void XIAMCAsmInfo::anchor() {}

XIAMCAsmInfo::XIAMCAsmInfo(const Triple &TT, const MCTargetOptions &Options) {
  IsLittleEndian = false;
  CodePointerSize = 8;
  CalleeSaveStackSlotSize = 8;

  Data8bitsDirective = "\t.byte\t";
  Data16bitsDirective = "\t.short\t";
  Data32bitsDirective = "\t.long\t";
  Data64bitsDirective = "\t.quad\t";
  ZeroDirective = "\t.zero\t";
  CommentString = "#";

  PrivateGlobalPrefix = ".L";
  UsesELFSectionDirectiveForBSS = true;
  SupportsDebugInformation = false;
}
