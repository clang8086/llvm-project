; RUN: not llvm-mc -triple=i8086 %s 2>&1 | FileCheck %s

nop ax
; CHECK: :[[@LINE-1]]:5: error: unexpected operand
bogus
; CHECK: :[[@LINE-1]]:1: error: invalid instruction mnemonic
mov cs, ax
; CHECK: error: invalid operand
mov cs, [bx]
; CHECK: error: invalid operand
pop cs
; CHECK: error: invalid operand
shl ax, 2
; CHECK: error: invalid operand
push 1
; CHECK: error: invalid operand
imul ax, bx
; CHECK: error: invalid operand
pusha
; CHECK: error: invalid instruction
leave
; CHECK: error: invalid instruction
insb
; CHECK: error: invalid instruction
mov ax, eax
; CHECK: error: invalid 8086 register
mov ax, [sp]
; CHECK: error: invalid 8086 address
mov ax, [bx+bp]
; CHECK: error: invalid 8086 address
mov ax, [di+si]
; CHECK: error: invalid 8086 address
mov ax, cl
; CHECK: error: invalid operand
mov [bx], 1
; CHECK: error: ambiguous memory size
inc [bx]
; CHECK: error: ambiguous memory size
add al, 256
; CHECK: error: invalid operand
lock add ax, bx
; CHECK: error: invalid lock
rep nop
; CHECK: error: invalid repeat
aad 9
; CHECK: error: invalid operand
jmp short disp 128
; CHECK: error: invalid operand
mov ax, [bx+si*2]
; CHECK: error:
mov ax, [bx+65536]
; CHECK: error: invalid operand
mov ax, [bx+si+di]
; CHECK: error: invalid 8086 address
mov cs, [1234h]
; CHECK: error: invalid operand
jmp far ax
; CHECK: error: invalid operand
