; REQUIRES: i8086
; RUN: split-file %s %t
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/bad.s -o %t/bad.o
; RUN: not ld.lld %t/bad.o -o %t/bad.com 2>&1 | FileCheck %s
; RUN: ld.lld -r %t/bad.o -o %t/partial.o
; RUN: not ld.lld %t/partial.o -o %t/bad.com 2>&1 | FileCheck %s
; CHECK-COUNT-4: relocation R_8086_PC8 out of range
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/good.s -o %t/good.o
; RUN: ld.lld %t/good.o -o %t/good.com
; RUN: %python -c "assert open(r'%t/good.com','rb').read() == bytes.fromhex('e802ff 90 ebfd eb00 757f e280 c3')"
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/large.s -o %t/large.o
; RUN: ld.lld %t/large.o -o %t/large.com
; RUN: %python -c "b=open(r'%t/large.com','rb').read(); i=b.index(b'\xb8'); p=int.from_bytes(b[i+1:i+3],'little')-256; assert b[p:p+2]==b'\x2a\x00' and int.from_bytes(b[i+4:i+6],'little')==256+i+6"

; RUN: llvm-mc -triple=i8086 -filetype=obj %t/wrap.s -o %t/wrap.o
; RUN: ld.lld %t/wrap.o -o %t/wrap.com
; RUN: %python -c "assert open(r'%t/wrap.com','rb').read().endswith(bytes.fromhex('b8 ec 08 8b 9f 07 00 c3'))"

;--- wrap.s
.globl _start
_start:
  mov ax, high+25536
  mov bx, [bx+end-_start]
end: ret
.bss
.space 42000
high: .space 1

;--- bad.s
.globl _start, target
_start:
  jne local
  loop target+256
  jmp short target+126
  je target-129
target: ret
.section .text.zz,"ax"
.space 256, 0xcc
local: ret

;--- good.s
.globl _start, target
_start:
  call 5
1: nop
  jmp 1b
  jmp 1f
1:
  jne target+125
  loop target-128
target: ret

;--- large.s
.globl _start, big
_start:
  mov ax, constant
  mov bx, big-40000
  .space 40000
big: ret
.section .rodata.cst2,"aM",@progbits,2
.space 32768
constant: .word 42
