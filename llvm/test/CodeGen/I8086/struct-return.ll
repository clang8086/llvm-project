; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs %s -o - | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: cmp %t.o %t.mc.o
; RUN: llc -mtriple=i8086 -enable-new-pm -verify-machineinstrs < %s | FileCheck %s

%pair = type { i16, i16 }
%odd = type <{ i16, i8 }>

define void @make(ptr sret(%pair) %out, i16 %a, i16 %b) {
; CHECK-LABEL: make:
; CHECK:       mov bx, [bp+4]
; CHECK:       mov [bx], ax
; CHECK:       mov ax, [bp+8]
; CHECK:       mov [bx], ax
; CHECK:       mov ax, [bp+4]
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  store i16 %a, ptr %out
  %second = getelementptr %pair, ptr %out, i16 0, i32 1
  store i16 %b, ptr %second
  ret void
}

define %pair @make_pair(i16 %a, i16 %b) {
; CHECK-LABEL: make_pair:
; CHECK:       mov bx, [bp+4]
; CHECK:       mov ax, [bp+6]
; CHECK:       mov [bx], ax
; CHECK:       mov ax, [bp+8]
; CHECK:       mov [bx], ax
; CHECK:       mov ax, [bp+4]
; CHECK-NEXT:  pop bp
; CHECK-NEXT:  ret
  %s = insertvalue %pair poison, i16 %a, 0
  %v = insertvalue %pair %s, i16 %b, 1
  ret %pair %v
}

define i16 @pair_sum(i16 %a, i16 %b) {
; CHECK-LABEL: pair_sum:
; CHECK:       mov ax, [bp+6]
; CHECK-NEXT:  push ax
; CHECK-NEXT:  mov ax, [bp+4]
; CHECK-NEXT:  push ax
; CHECK-NEXT:  lea [[PTR:[a-z]+]], [bp-6]
; CHECK-NEXT:  push [[PTR]]
; CHECK-NEXT:  call make_pair
; CHECK-NEXT:  add sp, 6
; CHECK:       mov ax, [bp-6]
; CHECK:       add ax, dx
  %p = call %pair @make_pair(i16 %a, i16 %b)
  %x = extractvalue %pair %p, 0
  %y = extractvalue %pair %p, 1
  %v = add i16 %x, %y
  ret i16 %v
}

define i16 @explicit_sum(i16 %a, i16 %b) {
; CHECK-LABEL: explicit_sum:
; CHECK:       lea [[PTR:[a-z]+]], [bp-6]
; CHECK-NEXT:  push [[PTR]]
; CHECK-NEXT:  call make
; CHECK-NEXT:  add sp, 6
  %r = alloca %pair
  call void @make(ptr sret(%pair) %r, i16 %a, i16 %b)
  %x = load i16, ptr %r
  %p = getelementptr %pair, ptr %r, i16 0, i32 1
  %y = load i16, ptr %p
  %v = add i16 %x, %y
  ret i16 %v
}

; Even a one-byte aggregate uses the hidden pointer.
define { i8 } @tiny(i8 %a) {
; CHECK-LABEL: tiny:
; CHECK:       mov bx, [bp+4]
; CHECK:       mov al, [bp+6]
; CHECK:       mov [bx], al
; CHECK:       mov ax, [bp+4]
  %s = insertvalue { i8 } poison, i8 %a, 0
  ret { i8 } %s
}

; Three bytes occupy two words. The caller must not read the padding byte.
define i16 @byval(ptr byval(%odd) align 1 %p, i16 %x) {
; CHECK-LABEL: byval:
; CHECK:       mov dx, [bp+8]
; CHECK:       mov ax, [bp+4]
; CHECK:       lea bx, [bp+4]
; CHECK:       add bx, 2
; CHECK:       mov dl, [bx]
  %a = load i16, ptr %p, align 1
  %q = getelementptr %odd, ptr %p, i16 0, i32 1
  %b = load i8, ptr %q
  %c = zext i8 %b to i16
  %d = add i16 %a, %x
  %e = sub i16 %d, %c
  ret i16 %e
}

define i16 @use_byval(ptr %arg, i16 %x) {
; CHECK-LABEL: use_byval:
; CHECK:       mov ax, [bp+6]
; CHECK-NEXT:  push ax
; CHECK:       add si, 2
; CHECK-NEXT:  mov al, [si]
; CHECK:       push dx
; CHECK-NEXT:  mov ax, [bx]
; CHECK-NEXT:  push ax
; CHECK-NEXT:  call byval
; CHECK-NEXT:  add sp, 6
  %v = call i16 @byval(ptr byval(%odd) align 1 %arg, i16 %x)
  ret i16 %v
}
