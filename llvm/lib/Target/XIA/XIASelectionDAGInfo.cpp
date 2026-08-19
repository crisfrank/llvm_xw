//===-- XIASelectionDAGInfo.cpp - XIA SelectionDAG metadata --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIASelectionDAGInfo.h"

#define GET_SDNODE_DESC
#include "XIAGenSDNodeInfo.inc"

using namespace llvm;

XIASelectionDAGInfo::XIASelectionDAGInfo()
    : SelectionDAGGenTargetInfo(XIAGenSDNodeInfo) {}

XIASelectionDAGInfo::~XIASelectionDAGInfo() = default;
