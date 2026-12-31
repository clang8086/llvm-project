; RUN: not llvm-mc -triple=i8086 -filetype=obj %s -o %t 2>&1 | FileCheck %s
; RUN: llvm-mc -triple=i8086 %s | not llvm-mc -triple=i8086 -filetype=obj -o %t 2>&1 | FileCheck %s
jmp short end
jnz end
.space 128
end:
; CHECK-COUNT-2: error: short branch out of range
