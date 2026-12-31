; REQUIRES: i8086
; RUN: llvm-mc -filetype=obj -triple=i8086 %s -o %t.o
; RUN: ld.lld %t.o -o %t.com
; RUN: %python -c "assert open(r'%t.com','rb').read() == b'\xeb\x7f' + bytes(127) + b'\x90\xc3'"
; RUN: ld.lld -e next %t.o -o %t.near
; RUN: %python -c "assert open(r'%t.near','rb').read() == b'\xe9\x7f\x00' + bytes(126) + b'\x90\xc3'"
; RUN: printf '.bss\n.space 65280\n' | llvm-mc -triple=i8086 -filetype=obj -o %t.bss
; RUN: not ld.lld %t.o %t.bss -o %t.big 2>&1 | FileCheck %s
; CHECK: section .bss does not fit in the DOS COM segment

; Native .text is aligned to four bytes. Adding a jump moves it to
; 0x104, putting _start at 0x181 and next one byte out of short range.
.globl _start, next
.space 125
_start:
  nop
next:
  ret
