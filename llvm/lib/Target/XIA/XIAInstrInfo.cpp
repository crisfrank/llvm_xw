//===-- XIAInstrInfo.cpp - XIA instruction information ------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIAInstrInfo.h"
#include "XIASubtarget.h"

#define GET_INSTRINFO_CTOR_DTOR
#include "XIAGenInstrInfo.inc"

using namespace llvm;

XIAInstrInfo::XIAInstrInfo(const XIASubtarget &STI)
    : XIAGenInstrInfo(STI, RI), RI() {}
