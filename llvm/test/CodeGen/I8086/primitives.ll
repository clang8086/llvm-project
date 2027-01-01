; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs -asm-verbose=false < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs < %s | FileCheck %s --check-prefix=SPILL
; RUN: llc -mtriple=i8086 -enable-new-pm -verify-machineinstrs -asm-verbose=false < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs %s -o - | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: cmp %t.o %t.mc.o
; RUN: llvm-objdump -dr %t.o | FileCheck %s --check-prefix=OBJ

define i8 @byte_constant() {
; CHECK-LABEL: byte_constant:
; CHECK:       mov al, -1
; CHECK:       ret
  ret i8 -1
}

define i8 @byte_ops(i8 %a, i8 %b, i8 %c, i8 %d) {
; CHECK-LABEL: byte_ops:
; CHECK:       add al, dl
; CHECK:       xor al, dl
; CHECK:       and al, dl
; CHECK:       ret
  %sum = add i8 %a, %b
  %bits = xor i8 %sum, %c
  %masked = and i8 %bits, %d
  ret i8 %masked
}

define i16 @word_ops(i16 %a, i16 %b) {
; CHECK-LABEL: word_ops:
; CHECK:       sub ax, dx
; CHECK-NEXT:  or ax, 256
; CHECK:       ret
  %diff = sub i16 %a, %b
  %bits = or i16 %diff, 256
  ret i16 %bits
}

define i16 @short_imm(i16 %a, i16 %b) {
; CHECK-LABEL: short_imm:
; CHECK:       add {{[a-z]+}}, -128
; OBJ-LABEL: <short_imm>:
; OBJ:         {{(83 c[0-7] 80|05 80 ff)}}{{.*}}add
  %sum = add i16 %b, -128
  %r = xor i16 %sum, %a
  ret i16 %r
}

define i8 @negate(i8 %a) {
; CHECK-LABEL: negate:
; CHECK:       neg al
  %v = sub i8 0, %a
  ret i8 %v
}

define i16 @invert(i16 %a) {
; CHECK-LABEL: invert:
; CHECK:       not ax
  %v = xor i16 %a, -1
  ret i16 %v
}

define i16 @shift_one(i16 %a) {
; CHECK-LABEL: shift_one:
; CHECK:       sar ax, 1
; OBJ-LABEL: <shift_one>:
; OBJ:         d1 f8
  %v = ashr i16 %a, 1
  ret i16 %v
}

define i8 @shift_three(i8 %a) {
; CHECK-LABEL: shift_three:
; CHECK:       mov cl, 3
; CHECK:       shr al, cl
  %v = lshr i8 %a, 3
  ret i8 %v
}

declare i16 @llvm.fshl.i16(i16, i16, i16)
declare i8 @llvm.fshr.i8(i8, i8, i8)

define i16 @rotate_word(i16 %x, i16 %n) {
; CHECK-LABEL: rotate_word:
; CHECK:       rol ax, cl
  %v = call i16 @llvm.fshl.i16(i16 %x, i16 %x, i16 %n)
  ret i16 %v
}

define i8 @rotate_byte(i8 %x) {
; CHECK-LABEL: rotate_byte:
; CHECK:       ror al, 1
  %v = call i8 @llvm.fshr.i8(i8 %x, i8 %x, i8 1)
  ret i8 %v
}

define i8 @shift_byte(i8 %amount, i8 %value) {
; CHECK-LABEL: shift_byte:
; CHECK:       mov cl, [bp+4]
; CHECK:       shl al, cl
  %v = shl i8 %value, %amount
  ret i8 %v
}

define i16 @shift_word(i16 %amount, i16 %value) {
; CHECK-LABEL: shift_word:
; CHECK:       mov cl, [bp+4]
; CHECK:       shl ax, cl
  %v = shl i16 %value, %amount
  ret i16 %v
}

declare void @clobber()

define i8 @spill_byte(i8 %a, i8 %b) {
; SPILL-LABEL: spill_byte:
; SPILL:       push bp
; SPILL-NEXT:  mov bp, sp
; SPILL-NEXT:  sub sp, 2
; SPILL:       mov [bp-1], al
; SPILL-NEXT:  call clobber
; SPILL-NEXT:  mov al, [bp-1]
; SPILL-NEXT:  mov sp, bp
; SPILL-NEXT:  pop bp
; SPILL-NEXT:  ret
  %sum = add i8 %a, %b
  call void @clobber()
  ret i8 %sum
}

define i16 @spill_word(i16 %a, i16 %b) {
; SPILL-LABEL: spill_word:
; SPILL:       mov [bp-2], ax
; SPILL-NEXT:  call clobber
; SPILL-NEXT:  mov ax, [bp-2]
  %sum = add i16 %a, %b
  call void @clobber()
  ret i16 %sum
}

define i16 @sign_extend(i8 %a) {
; CHECK-LABEL: sign_extend:
; CHECK:       cbw
; CHECK:       ret
  %v = sext i8 %a to i16
  ret i16 %v
}

define i16 @zero_extend(i8 %a) {
; CHECK-LABEL: zero_extend:
; CHECK:       mov dl, [bp+4]
; CHECK-NEXT:  mov ax, 0
; CHECK-NEXT:  mov al, dl
  %v = zext i8 %a to i16
  ret i16 %v
}

define i8 @truncate(i16 %a, i16 %b) {
; CHECK-LABEL: truncate:
; CHECK:       mov al, [bp+6]
; CHECK:       ret
  %v = trunc i16 %b to i8
  ret i8 %v
}

define signext i8 @signed_result(i8 %a) {
; CHECK-LABEL: signed_result:
; CHECK:       cbw
; CHECK:       ret
  ret i8 %a
}

define i16 @extended_arg(i8 zeroext %a) {
; CHECK-LABEL: extended_arg:
; CHECK:       mov ax, [bp+4]
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  %v = zext i8 %a to i16
  ret i16 %v
}

define i8 @mul_byte(i8 %a, i8 %b) {
; CHECK-LABEL: mul_byte:
; CHECK:       imul dl
; CHECK:       ret
  %v = mul i8 %a, %b
  ret i8 %v
}

define i16 @mul_word(i16 %a, i16 %b) {
; CHECK-LABEL: mul_word:
; CHECK:       imul dx
; CHECK:       ret
  %v = mul i16 %a, %b
  ret i16 %v
}

define i8 @unsigned_byte(i8 %a, i8 %b) {
; CHECK-LABEL: unsigned_byte:
; CHECK:       mov ax, 0
; CHECK:       mov al, {{[a-d][lh]}}
; CHECK:       div dl
; CHECK-NEXT:  mov al, ah
  %v = urem i8 %a, %b
  ret i8 %v
}

define i8 @signed_byte(i8 %a, i8 %b) {
; CHECK-LABEL: signed_byte:
; CHECK:       cbw
; CHECK:       cwd
; CHECK-NEXT:  idiv {{[a-d]x|si|di}}
; CHECK:       ret
  %v = sdiv i8 %a, %b
  ret i8 %v
}

define i16 @signed_word(i16 %a, i16 %b) {
; CHECK-LABEL: signed_word:
; CHECK:       mov [[DIVISOR:[a-z]+]], [bp+6]
; CHECK:       cmp [[DIVISOR]], 1
; CHECK:       cwd
; CHECK-NEXT:  idiv [[DIVISOR]]
; CHECK-NEXT:  mov ax, dx
  %v = srem i16 %a, %b
  ret i16 %v
}

define i16 @quotient_and_remainder(i16 %a, i16 %b) {
; CHECK-LABEL: quotient_and_remainder:
; CHECK:       mov dx, 0
; CHECK:       mov [[DIVISOR:[a-z]+]], [bp+6]
; CHECK-NEXT:  div [[DIVISOR]]
; CHECK-NEXT:  add ax, dx
; CHECK:       ret
  %q = udiv i16 %a, %b
  %r = urem i16 %a, %b
  %sum = add i16 %q, %r
  ret i16 %sum
}

define i16 @read_word(ptr %p) {
; CHECK-LABEL: read_word:
; CHECK:       mov [[ADDR:bx|si|di]], [bp+4]
; CHECK-NEXT:  mov ax, {{\[}}[[ADDR]]{{\]}}
  %v = load i16, ptr %p
  ret i16 %v
}

define void @write_word(ptr %p, i16 %v) {
; CHECK-LABEL: write_word:
; CHECK:       mov [bx], ax
  store i16 %v, ptr %p
  ret void
}

define i16 @read_signed_byte(ptr %p) {
; CHECK-LABEL: read_signed_byte:
; CHECK:       mov al, [bx]
; CHECK-NEXT:  cbw
  %v = load i8, ptr %p
  %w = sext i8 %v to i16
  ret i16 %w
}

define void @write_byte(ptr %p, i16 %v) {
; CHECK-LABEL: write_byte:
; CHECK:       mov [bx], al
  %b = trunc i16 %v to i8
  store i8 %b, ptr %p
  ret void
}

@data = external global [2 x i16]

define i16 @global_word() {
; CHECK-LABEL: global_word:
; CHECK:       mov bx, data+2
; CHECK-NEXT:  mov ax, [bx]
; OBJ-LABEL: <global_word>:
; OBJ:         R_8086_16 data+0x2
  %v = load i16, ptr getelementptr ([2 x i16], ptr @data, i16 0, i16 1)
  ret i16 %v
}
