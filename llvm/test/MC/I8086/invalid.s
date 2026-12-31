; RUN: not llvm-mc -triple=i8086 %s 2>&1 | FileCheck %s

nop ax
; CHECK: :[[@LINE-1]]:5: error: unexpected operand
bogus
; CHECK: :[[@LINE-1]]:1: error: invalid instruction mnemonic
