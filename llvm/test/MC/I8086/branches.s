; RUN: llvm-mc -triple=i8086 -filetype=obj %s | llvm-readobj -r -x .text - | FileCheck %s

jmp target
.space 128
target:
jne target
mov bx, target
call ext
jmp $
jmp next
next:
jmp near next

; CHECK: 0x86 R_8086_16 .text 0x83
; CHECK: 0x89 R_8086_PC16 ext 0xFFFFFFFE
; CHECK: 0x00000000 e9800000
; CHECK: 0x00000080 00000075 febb0000 e80000eb feeb00e9
; CHECK: 0x00000090 fdff
