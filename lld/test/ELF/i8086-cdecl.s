; REQUIRES: i8086
; RUN: split-file %s %t
; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs -filetype=obj %t/record.ll -o %t/record.o
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/driver.s -o %t/driver.o
; RUN: ld.lld %t/driver.o %t/record.o -o %t/program.com
; RUN: %python -c "p = open(r'%t/program.com','rb').read(); assert p[4:14] == bytes.fromhex('b8 42 01 50 e8 15 00 83 c4 04'); assert p[48:59] == bytes.fromhex('e8 e3 ff 83 c4 02 89 04 8b 46 04')"

; The driver passes the near result address at 0142h. The generated callee
; calls back into the driver, stores the word through the pointer and returns
; the pointer in AX. Both callers clean up their own stack arguments.

;--- record.ll
%record = type { i16 }
declare i16 @double_word(i16)

define %record @make_record(i16 %n) {
  %value = call i16 @double_word(i16 %n)
  %r = insertvalue %record poison, i16 %value, 0
  ret %record %r
}

;--- driver.s
.globl _start, double_word
_start:
  mov ax, 21
  push ax
  mov ax, result
  push ax
  call make_record
  add sp, 4
  mov bx, ax
  mov al, [bx]
  mov ah, 4ch
  int 21h

double_word:
  push bp
  mov bp, sp
  mov ax, [bp+4]
  add ax, ax
  pop bp
  ret

.data
result: .word 0
