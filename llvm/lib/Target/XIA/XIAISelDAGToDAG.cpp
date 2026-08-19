//===-- XIAISelDAGToDAG.cpp - XIA DAG instruction selector ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/XIAMCTargetDesc.h"
#include "XIA.h"
#include "XIATargetMachine.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

#define DEBUG_TYPE "xia-isel"
#define PASS_NAME "XIA DAG->DAG Pattern Instruction Selection"

namespace {

class XIADAGToDAGISel final : public SelectionDAGISel {
public:
  explicit XIADAGToDAGISel(XIATargetMachine &TM) : SelectionDAGISel(TM) {}

  void Select(SDNode *N) override {
    if (N->isMachineOpcode())
      return;
    SelectCode(N);
  }

#include "XIAGenDAGISel.inc"
};

class XIADAGToDAGISelLegacy final : public SelectionDAGISelLegacy {
public:
  static char ID;

  explicit XIADAGToDAGISelLegacy(XIATargetMachine &TM)
      : SelectionDAGISelLegacy(ID, std::make_unique<XIADAGToDAGISel>(TM)) {}
};

} // namespace

char XIADAGToDAGISelLegacy::ID = 0;

INITIALIZE_PASS(XIADAGToDAGISelLegacy, DEBUG_TYPE, PASS_NAME, false, false)

FunctionPass *llvm::createXIAISelDag(XIATargetMachine &TM) {
  return new XIADAGToDAGISelLegacy(TM);
}
