; REQUIRES: i8086
; RUN: split-file %s %t
; RUN: llc -mtriple=i8086-unknown-none -verify-machineinstrs -filetype=obj %t/value.ll -o %t/value.o
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/driver.s -o %t/driver.o
; RUN: ld.lld %t/driver.o %t/value.o -o %t/program.com
; RUN: %python -c "assert open(r'%t/program.com','rb').read() == bytes.fromhex('e8 05 00 b4 4c cd 21 cc b8 34 12 c3')"

; The near call skips the four-byte exit sequence and one byte of .text padding.

;--- value.ll
define i16 @value() {
  ret i16 4660
}

;--- driver.s
.globl _start
_start:
  call value
  mov ah, 4ch
  int 21h
