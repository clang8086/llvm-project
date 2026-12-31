; RUN: llvm-mc -triple=i8086 -filetype=obj %s -o %t
; RUN: llvm-readobj -h -r -x .text -x .data %t | FileCheck %s
; RUN: llvm-objdump -d %t | FileCheck %s --check-prefix=DIS
; RUN: obj2yaml %t | yaml2obj | llvm-readobj -h -r -x .text -x .data - | FileCheck %s

mov ax, external+4
call function
jne other
salc

.data
.word external+2
.byte small
.long external

; CHECK: Format: elf32-i8086
; CHECK: Arch: i8086
; CHECK: Class: 32-bit
; CHECK: DataEncoding: LittleEndian
; CHECK: Type: Relocatable
; CHECK: Machine: EM_8086 (0x8086)
; CHECK: .rela.text {
; CHECK-NEXT: 0x1 R_8086_16 external 0x4
; CHECK-NEXT: 0x4 R_8086_PC16 function 0xFFFFFFFE
; CHECK-NEXT: 0x7 R_8086_PC8 other 0xFFFFFFFF
; CHECK: .rela.data {
; CHECK-NEXT: 0x0 R_8086_16 external 0x2
; CHECK-NEXT: 0x2 R_8086_8 small
; CHECK-NEXT: 0x3 R_8086_32 external
; CHECK: 0x00000000 b80000e8 00007500 d6
; CHECK: 0x00000000 00000000 000000

; DIS: file format elf32-i8086
; DIS: mov ax, 0
; DIS: call disp 0
; DIS: jne disp 0
; DIS: salc
