; RUN: not --crash llc -mtriple=xia64-xia-none -filetype=asm < %s 2>&1 | FileCheck %s

target triple = "xia64-xia-none"

define void @takes_argument(i64 %value) {
entry:
  ret void
}

; CHECK: LLVM ERROR: XIA v0 only supports void(void) functions
