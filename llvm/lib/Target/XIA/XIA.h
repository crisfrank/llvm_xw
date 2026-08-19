//===-- XIA.h - Top-level XIA backend interface -------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_XIA_XIA_H
#define LLVM_LIB_TARGET_XIA_XIA_H

#include "llvm/Pass.h"

namespace llvm {

class FunctionPass;
class PassRegistry;
class XIATargetMachine;

FunctionPass *createXIAISelDag(XIATargetMachine &TM);

void initializeXIAAsmPrinterPass(PassRegistry &);
void initializeXIADAGToDAGISelLegacyPass(PassRegistry &);

} // namespace llvm

#endif // LLVM_LIB_TARGET_XIA_XIA_H
