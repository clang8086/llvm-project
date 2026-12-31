; RUN: llvm-mc -triple=i8086 %s -o %t.s
; RUN: FileCheck %s < %t.s
; RUN: llvm-mc -triple=i8086 -filetype=obj %s -o %t.o
; RUN: llvm-mc -triple=i8086 -filetype=obj %t.s -o %t.replay
; RUN: cmp %t.o %t.replay

call "si"
mov ax, ["AX"+2]
mov dx, [bx+"near"]
mov bx, "sp"
jmp near 1f
1: nop
jmp short 1b
jmp 2f
2: call 5
mov al, hi
mov ah, lo
mov ax, [bx+max]
mov bx, min
.set hi, 255
.set lo, -128
.set max, 65535
.set min, -32768

; CHECK: call "si"
; CHECK: mov ax, ["AX"+2]
; CHECK: mov dx, [bx+"near"]
; CHECK: mov bx, "sp"
; CHECK: jmp near .L
; CHECK: jmp short .L
; CHECK: jmp .L
; CHECK: call 5
