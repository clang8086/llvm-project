; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs %s -o - | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: cmp %t.o %t.mc.o
; RUN: llc -mtriple=i8086 -stop-after=finalize-isel %s -o - | FileCheck %s --check-prefix=MIR

define i16 @unsigned_less(i16 %a, i16 %b) {
; CHECK-LABEL: unsigned_less:
; CHECK:       cmp dx, ax
; CHECK-NEXT:  jae [[NO:.LBB[0-9_]+]]
; CHECK:       mov ax, 4
; CHECK:       [[NO]]:
; CHECK:       mov ax, 7
; MIR-LABEL: name: unsigned_less
; MIR:       CMPrm16 {{.*}}implicit-def dead $flags, implicit-def $cf
; MIR-NEXT:  JAE {{.*}}implicit $cf
  %c = icmp ult i16 %a, %b
  br i1 %c, label %yes, label %no
yes:
  ret i16 4
no:
  ret i16 7
}

define i16 @unsigned_above(i16 %a, i16 %b) {
; CHECK-LABEL: unsigned_above:
; CHECK:       cmp
; CHECK-NEXT:  ja
; MIR-LABEL: name: unsigned_above
; MIR:       CMPrm16 {{.*}}implicit-def $flags, implicit-def $cf
; MIR-NEXT:  JA {{.*}}implicit $cf, implicit $flags
  %c = icmp ugt i16 %a, %b
  %r = zext i1 %c to i16
  ret i16 %r
}

define i16 @signed_less(i8 %a, i8 %b) {
; CHECK-LABEL: signed_less:
; CHECK:       cmp dl, al
; CHECK-NEXT:  jl
; MIR-LABEL: name: signed_less
; MIR:       CMPrm8 {{.*}}implicit-def $flags, implicit-def $cf
; MIR-NEXT:  JL {{.*}}implicit $flags
  %c = icmp slt i8 %a, %b
  %r = zext i1 %c to i16
  ret i16 %r
}

define i1 @is_zero(i16 %a) {
; CHECK-LABEL: is_zero:
; CHECK:       test ax, ax
; CHECK-NEXT:  je
  %c = icmp eq i16 %a, 0
  ret i1 %c
}

define i16 @negative(i16 %a) {
; CHECK-LABEL: negative:
; CHECK:       cmp ax, -1
; CHECK-NEXT:  jle
  %c = icmp slt i16 %a, 0
  br i1 %c, label %yes, label %no
yes:
  ret i16 7
no:
  ret i16 4
}

define i8 @test_byte(i8 %a, i8 %b) {
; CHECK-LABEL: test_byte:
; CHECK-NOT:   and
; CHECK:       test dl, al
; CHECK-NEXT:  je
; MIR-LABEL: name: test_byte
; MIR:       TEST8 {{.*}}implicit-def $flags, implicit-def $cf
; MIR-NEXT:  JE {{.*}}implicit $flags
  %mask = and i8 %a, %b
  %c = icmp eq i8 %mask, 0
  %r = select i1 %c, i8 1, i8 2
  ret i8 %r
}

define i16 @test_word(i16 %a) {
; CHECK-LABEL: test_word:
; CHECK-NOT:   and
; CHECK:       test ax, 4660
; CHECK-NEXT:  jne
  %mask = and i16 %a, 4660
  %c = icmp ne i16 %mask, 0
  %r = select i1 %c, i16 1, i16 2
  ret i16 %r
}

define i16 @select_word(i16 %a, i16 %b, i16 %x, i16 %y) {
; CHECK-LABEL: select_word:
; CHECK:       cmp
; CHECK-NEXT:  jg
; MIR-LABEL: name: select_word
; MIR:       JG
; MIR:       PHI
  %c = icmp sgt i16 %a, %b
  %v = select i1 %c, i16 %x, i16 %y
  ret i16 %v
}

define i16 @loop(i16 %n) {
; CHECK-LABEL: loop:
; CHECK:       [[BACK:.LBB[0-9_]+]]:
; CHECK:       dec ax
; CHECK-NEXT:  test ax, ax
; CHECK-NEXT:  jne [[BACK]]
; MIR-LABEL: name: loop
; MIR:       DEC {{.*}}implicit-def dead $flags
; MIR-NOT:   implicit-def {{.*}}$cf
; MIR-NEXT:  {{.*}}TEST16
entry:
  br label %header
header:
  %i = phi i16 [ %n, %entry ], [ %j, %header ]
  %j = sub i16 %i, 1
  %c = icmp eq i16 %j, 0
  br i1 %c, label %exit, label %header
exit:
  ret i16 %j
}

define i16 @dispatch(i16 %n) {
; CHECK-LABEL: dispatch:
; CHECK:       cmp ax, 6
; CHECK-NEXT:  ja
; CHECK:       mov bx, [[TABLE:.LJTI[0-9_]+]]
; CHECK:       jmp ax
; CHECK:       [[TABLE]]:
; CHECK-COUNT-7: .short .LBB
  switch i16 %n, label %default [
    i16 0, label %a
    i16 1, label %b
    i16 2, label %c
    i16 3, label %d
    i16 4, label %e
    i16 5, label %f
    i16 6, label %g
  ]
a:
  ret i16 1
b:
  ret i16 9
c:
  ret i16 5
d:
  ret i16 2
e:
  ret i16 30
f:
  ret i16 100
g:
  ret i16 64
default:
  ret i16 0
}
