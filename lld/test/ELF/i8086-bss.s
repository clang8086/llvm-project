; REQUIRES: i8086
; RUN: llvm-mc -triple=i8086 -filetype=obj %s -o %t.o
; RUN: ld.lld %t.o -o %t.empty
; RUN: %python -c "assert open(r'%t.empty','rb').read() == bytes.fromhex('bf0701b90701c3')"
; RUN: echo '.bss' > %t.s
; RUN: echo '.space 5' >> %t.s
; RUN: llvm-mc -triple=i8086 -filetype=obj %t.s -o %t.bss
; RUN: ld.lld %t.o %t.bss -o %t.com
; RUN: %python -c "assert open(r'%t.com','rb').read() == bytes.fromhex('505157fc31c0bf1c01b90500f3aa5f5958eb0100bf1c01b92101c3cc')"

; RUN: ld.lld -e custom %t.o %t.bss -o %t.custom
; RUN: %python -c "assert open(r'%t.custom','rb').read() == bytes.fromhex('505157fc31c0bf1c01b90500f3aa5f5958eb0400bf1c01b92101c3cc')"

; A read-only NOBITS section must follow initialized data. The single clear
; spans .bss, the alignment gap and .extra, from 0x11d through 0x136.
; RUN: echo '.section .extra,"a",@nobits' > %t.extra.s
; RUN: echo '.p2align 4' >> %t.extra.s
; RUN: echo '.space 7' >> %t.extra.s
; RUN: echo '.data' >> %t.extra.s
; RUN: echo '.byte 0x55' >> %t.extra.s
; RUN: llvm-mc -triple=i8086 -filetype=obj %t.extra.s -o %t.extra
; RUN: ld.lld %t.o %t.bss %t.extra -o %t.multi
; RUN: %python -c "assert open(r'%t.multi','rb').read() == bytes.fromhex('505157fc31c0bf1d01b91a00f3aa5f5958eb0100bf1d01b93701c3cc55')"

.globl custom
.globl _start
_start:
  mov di, __bss_start
custom:
  mov cx, _end
  ret
