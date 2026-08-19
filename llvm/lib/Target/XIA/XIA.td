//===-- XIA.td - Describe the XIA target machine -----------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// XIA v0 is deliberately a compiler bring-up target.  It models only enough
// of an abstract 64-bit big-endian machine to lower void(void) functions to a RET
// instruction.  It does not yet define an executable instruction encoding.
//
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

include "XIARegisterInfo.td"
defm : RemapAllTargetPseudoPointerOperands<GPR64>;

include "XIAInstrInfo.td"

def XIAInstrInfo : InstrInfo;

def : Processor<"generic", NoItineraries, []>;

def XIAInstPrinter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
  bit isMCAsmWriter = 1;
}

def XIA : Target {
  let InstructionSet = XIAInstrInfo;
  let AssemblyWriters = [XIAInstPrinter];
}
