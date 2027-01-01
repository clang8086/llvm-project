; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs -asm-verbose=false < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs %s -o - | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: cmp %t.o %t.mc.o
; RUN: llc -mtriple=i8086 -enable-new-pm -verify-machineinstrs -asm-verbose=false < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -stop-after=finalize-isel < %s | FileCheck %s --check-prefix=MIR
; RUN: llvm-objdump -dr %t.o | FileCheck %s --check-prefix=OBJ

declare i16 @external(i16, i16)
declare void @empty()

define i16 @diff(i16 %a, i16 %b) {
; CHECK-LABEL: diff:
; CHECK:       push bp
; CHECK-NEXT:  mov bp, sp
; CHECK:       mov dx, [bp+6]
; CHECK:       mov ax, [bp+4]
; CHECK-NEXT:  sub ax, dx
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  %v = sub i16 %a, %b
  ret i16 %v
}

define i16 @call_constants() {
; CHECK-LABEL: call_constants:
; CHECK:       mov ax, 7
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, 9
; CHECK-NEXT:  push ax
; CHECK-NEXT:  call external
; CHECK-NEXT:  add sp, 4
; CHECK-NEXT:  ret
; MIR-LABEL: name: call_constants
; MIR:       ADJCALLSTACKDOWN 4, 0
; MIR:       CALL @external, csr_i8086
; MIR:       ADJCALLSTACKUP 4, 0
; OBJ-LABEL: <call_constants>:
; OBJ:       R_8086_PC16 external-0x2
  %v = call i16 @external(i16 9, i16 7)
  ret i16 %v
}

define void @call_no_args() {
; CHECK-LABEL: call_no_args:
; CHECK:       call empty
; CHECK-NEXT:  ret
  call void @empty()
  ret void
}

define i16 @indirect(ptr %fn, i16 %a, i16 %b) {
; CHECK-LABEL: indirect:
; CHECK:       mov ax, [bp+8]
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, [bp+6]
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, [bp+4]
; CHECK-NEXT:  call ax
; CHECK-NEXT:  add sp, 4
; OBJ-LABEL: <indirect>:
; OBJ:       ff d{{[0-7]}}{{.*}}call
  %v = call i16 %fn(i16 %a, i16 %b)
  ret i16 %v
}

define i16 @live_across_call(i16 %a, i16 %b) {
; CHECK-LABEL: live_across_call:
; CHECK:       mov [bp-2], si
; CHECK-NEXT:  mov [bp-4], di
; CHECK:       call external
; CHECK-NEXT:  add sp, 4
; CHECK:       mov di, [bp-4]
; CHECK-NEXT:  mov si, [bp-2]
; CHECK-NEXT:  mov sp, bp
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  %v = call i16 @external(i16 %a, i16 %b)
  %x = add i16 %v, %a
  %r = sub i16 %x, %b
  ret i16 %r
}

declare signext i8 @bytes(i8 signext, i8 zeroext, i8)

define i16 @call_bytes(i8 %a, i8 %b) {
; CHECK-LABEL: call_bytes:
; CHECK:       push
; CHECK:       push
; CHECK:       cbw
; CHECK-NEXT:  push ax
; CHECK-NEXT:  call bytes
; CHECK-NEXT:  add sp, 6
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  %v = call signext i8 @bytes(i8 signext %a, i8 zeroext %b, i8 42)
  %r = sext i8 %v to i16
  ret i16 %r
}

define i32 @word_pair(i32 %a) {
; CHECK-LABEL: word_pair:
; CHECK:       mov ax, [bp+4]
; CHECK:       mov dx, [bp+6]
; CHECK:       ret
  ret i32 %a
}

declare void @llvm.va_start(ptr)
declare void @llvm.va_end(ptr)

define i16 @variadic(i16 %n, ...) {
; CHECK-LABEL: variadic:
; CHECK:       lea {{[a-z]+}}, [bp+6]
; CHECK:       add {{[a-z]+}}, 6
; CHECK:       ret
  %ap = alloca ptr, align 2
  call void @llvm.va_start(ptr %ap)
  %a = va_arg ptr %ap, i16
  %b = va_arg ptr %ap, i8
  %c = va_arg ptr %ap, i16
  call void @llvm.va_end(ptr %ap)
  %v = zext i8 %b to i16
  %d = add i16 %a, %v
  %r = add i16 %d, %c
  ret i16 %r
}

define i16 @call_variadic() {
; CHECK-LABEL: call_variadic:
; CHECK:       mov ax, 200
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, 7
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, 100
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, 3
; CHECK-NEXT:  push ax
; CHECK-NEXT:  call variadic
; CHECK-NEXT:  add sp, 8
  %v = call i16 (i16, ...) @variadic(i16 3, i16 100, i8 7, i16 200)
  ret i16 %v
}

define i16 @large_frame(i16 %v) {
; CHECK-LABEL: large_frame:
; CHECK:       sub sp, 256
; CHECK:       mov [bp-256], ax
; CHECK-NEXT:  mov ax, [bp-256]
; CHECK-NEXT:  mov sp, bp
; OBJ-LABEL: <large_frame>:
; OBJ:       89 86 00 ff
; OBJ:       8b 86 00 ff
  %buf = alloca [256 x i8], align 2
  store volatile i16 %v, ptr %buf
  %r = load volatile i16, ptr %buf
  ret i16 %r
}

define i16 @dynamic_frame(i16 %n, i16 %x) {
; CHECK-LABEL: dynamic_frame:
; CHECK:       and {{[a-z]+}}, -2
; CHECK:       mov sp, {{[a-z]+}}
; CHECK:       call external
; CHECK-NEXT:  add sp, 4
; CHECK:       mov sp, bp
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  %buf = alloca i8, i16 %n, align 2
  store volatile i16 %x, ptr %buf, align 2
  %t = call i16 @external(i16 %n, i16 %x)
  %v = load volatile i16, ptr %buf, align 2
  %r = add i16 %v, %t
  ret i16 %r
}

declare ptr @llvm.frameaddress.p0(i32)
declare ptr @llvm.returnaddress(i32)

define ptr @frame_pointer() {
; CHECK-LABEL: frame_pointer:
; CHECK:       mov ax, bp
  %p = call ptr @llvm.frameaddress.p0(i32 0)
  ret ptr %p
}

define ptr @return_address() {
; CHECK-LABEL: return_address:
; CHECK:       mov ax, [bp+2]
  %p = call ptr @llvm.returnaddress(i32 0)
  ret ptr %p
}
