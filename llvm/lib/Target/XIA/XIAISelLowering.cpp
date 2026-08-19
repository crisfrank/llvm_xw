//===-- XIAISelLowering.cpp - XIA SelectionDAG lowering -----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "XIAISelLowering.h"
#include "MCTargetDesc/XIAMCTargetDesc.h"
#include "XIASelectionDAGInfo.h"
#include "XIASubtarget.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Type.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

static constexpr StringLiteral V0SignatureError =
    "XIA v0 only supports void(void) functions";

XIATargetLowering::XIATargetLowering(const TargetMachine &TM,
                                     const XIASubtarget &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i64, &XIA::GPR64RegClass);
  computeRegisterProperties(STI.getRegisterInfo());
  setStackPointerRegisterToSaveRestore(XIA::SP);
  setMaxAtomicSizeInBitsSupported(0);
}

SDValue XIATargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &, SelectionDAG &DAG,
    SmallVectorImpl<SDValue> &) const {
  const Function &F = DAG.getMachineFunction().getFunction();
  if (CallConv != CallingConv::C || IsVarArg || !Ins.empty() ||
      !F.arg_empty() || !F.getReturnType()->isVoidTy())
    report_fatal_error(V0SignatureError);
  return Chain;
}

SDValue XIATargetLowering::LowerCall(CallLoweringInfo &,
                                     SmallVectorImpl<SDValue> &) const {
  report_fatal_error("XIA v0 does not support function calls");
}

bool XIATargetLowering::CanLowerReturn(
    CallingConv::ID CallConv, MachineFunction &MF, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs, LLVMContext &,
    const Type *) const {
  const Function &F = MF.getFunction();
  if (CallConv != CallingConv::C || IsVarArg || !Outs.empty() ||
      !F.arg_empty() || !F.getReturnType()->isVoidTy())
    report_fatal_error(V0SignatureError);
  return true;
}

SDValue
XIATargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CallConv,
                               bool IsVarArg,
                               const SmallVectorImpl<ISD::OutputArg> &Outs,
                               const SmallVectorImpl<SDValue> &OutVals,
                               const SDLoc &DL, SelectionDAG &DAG) const {
  const Function &F = DAG.getMachineFunction().getFunction();
  if (CallConv != CallingConv::C || IsVarArg || !Outs.empty() ||
      !OutVals.empty() || !F.arg_empty() || !F.getReturnType()->isVoidTy())
    report_fatal_error(V0SignatureError);

  return DAG.getNode(XIAISD::RET, DL, MVT::Other, Chain);
}
