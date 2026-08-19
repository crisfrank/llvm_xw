//===-- XIASelectionDAGInfo.h - XIA SelectionDAG metadata ----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_XIA_XIASELECTIONDAGINFO_H
#define LLVM_LIB_TARGET_XIA_XIASELECTIONDAGINFO_H

#include "llvm/CodeGen/SelectionDAGTargetInfo.h"

#define GET_SDNODE_ENUM
#include "XIAGenSDNodeInfo.inc"

namespace llvm {

class XIASelectionDAGInfo : public SelectionDAGGenTargetInfo {
public:
  XIASelectionDAGInfo();
  ~XIASelectionDAGInfo() override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_XIA_XIASELECTIONDAGINFO_H
