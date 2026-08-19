//===-- XIARegisterInfo.td - XIA register definitions ------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

class XIAReg<bits<16> Enc, string Name, int DwarfNumber> : Register<Name> {
  let Namespace = "XIA";
  let HWEncoding = Enc;
  let DwarfNumbers = [DwarfNumber];
}

def R0 : XIAReg<0, "r0", 0>;
def SP : XIAReg<1, "sp", 1>;

// SP belongs to the value-compatible class so LLVM knows it is a 64-bit
// register. XIARegisterInfo reserves it, leaving R0 as the only allocatable
// register in v0.
def GPR64 : RegisterClass<"XIA", [i64], 64, (add R0, SP)>;

// XIA v0 has no supported calls and therefore no callee-saved registers.
def CSR_XIA : CalleeSavedRegs<(add)>;
