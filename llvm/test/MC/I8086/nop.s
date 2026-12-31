; RUN: llvm-mc -triple=i8086 -show-encoding %s | FileCheck %s
; RUN: llvm-mc -triple=i8086-unknown-none -mcpu=8086 -show-encoding %s | FileCheck %s
; RUN: not llvm-mc -triple=i8086 -filetype=obj %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=OBJ

nop
; CHECK: nop {{.*}}encoding: [0x90]
NOP ; Case insensitive mnemonic
; CHECK-NEXT: nop {{.*}}encoding: [0x90]

; OBJ: error: target does not support object emission
