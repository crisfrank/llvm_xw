//===-- XIATargetInfo.cpp - XIA Target Implementation --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TargetInfo/XIATargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

Target &llvm::getTheXIATarget() {
  static Target TheXIATarget;
  return TheXIATarget;
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeXIATargetInfo() {
  RegisterTarget<Triple::xia64, /*HasJIT=*/false> X(
      getTheXIATarget(), "xia64", "XIA 64-bit big-endian target", "XIA");
}
