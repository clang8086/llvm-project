; REQUIRES: i8086
; RUN: llvm-mc -filetype=obj -triple=i8086 %s -o %t.o
; RUN: ld.lld %t.o -o %t.com
; RUN: %python -c "assert open(r'%t.com','rb').read() == bytes.fromhex('ba0601cd21c30001')"
; RUN: ld.lld -m elf_i8086 -e print %t.o -o %t.short
; RUN: %python -c "assert open(r'%t.short','rb').read() == bytes.fromhex('eb050000ba0a01cd21c30401')"
; RUN: not ld.lld -e missing %t.o -o %t.err 2>&1 | FileCheck %s --check-prefix=MISSING
; RUN: not ld.lld -e message %t.o -o %t.err 2>&1 | FileCheck %s --check-prefix=DATA
; MISSING: cannot find DOS COM entry symbol missing
; DATA: DOS COM entry message must point into executable code

.globl _start, print, message
_start:
  mov dx, message
print:
  int 21h
  ret
.data
message:
  .word _start
