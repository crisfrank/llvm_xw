//===-- XIAInstrInfo.td - XIA instruction definitions ------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

def XIAret : SDNode<"XIAISD::RET", SDTNone, [SDNPHasChain]>;

class XIAInst<dag Outs, dag Ins, string Asm, list<dag> Pat> : Instruction {
  let Namespace = "XIA";
  let OutOperandList = Outs;
  let InOperandList = Ins;
  let AsmString = Asm;
  let Pattern = Pat;
}

let isReturn = 1, isTerminator = 1, isBarrier = 1, mayLoad = 0, mayStore = 0,
    hasSideEffects = 0, hasNoSchedulingInfo = 1 in {
  // RET is an abstract v0 instruction. Its binary encoding and concrete return
  // address mechanism are intentionally left for the simulator ISA milestone.
  def RET : XIAInst<(outs), (ins), "ret", [(XIAret)]>;
}
