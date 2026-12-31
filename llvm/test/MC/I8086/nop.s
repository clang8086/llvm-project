; RUN: llvm-mc -triple=i8086 -show-encoding %s | FileCheck %s
; RUN: llvm-mc -triple=i8086-unknown-none -mcpu=8086 -show-encoding %s | FileCheck %s

nop
; CHECK: nop {{.*}}encoding: [0x90]
NOP ; Case insensitive mnemonic
; CHECK-NEXT: nop {{.*}}encoding: [0x90]
