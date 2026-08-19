; RUN: llc -mtriple=xia64-xia-none -verify-machineinstrs -filetype=asm < %s | FileCheck %s

target triple = "xia64-xia-none"

define void @empty() {
entry:
  ret void
}

; CHECK-LABEL: empty:
; CHECK:       ret
