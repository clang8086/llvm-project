; RUN: not llvm-mc -triple=i8086 -filetype=obj %s -o %t 2>&1 | FileCheck %s
mov al, big8
mov al, small8
mov al, end-start
mov ax, big16
mov ax, [bx+big16]
mov ax, [small16]
.set big8, 256
.set small8, -129
.set big16, 65536
.set small16, -32769
start: .space 256
end:
; CHECK-COUNT-3: error: value out of range for 8-bit field
; CHECK-COUNT-3: error: value out of range for 16-bit field
jne external+4294967296
; CHECK: error: i8086 relocation addend out of range
