; RUN: llc -mtriple=i8086-unknown-none -verify-machineinstrs -O0 < %s | FileCheck %s
; RUN: llc -mtriple=i8086-unknown-none -verify-machineinstrs -O2 < %s | FileCheck %s
; RUN: llc -mtriple=i8086-unknown-none -verify-machineinstrs -enable-new-pm < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -stop-after=finalize-isel < %s | FileCheck %s --check-prefix=MIR
; RUN: llc -mtriple=i8086 -filetype=obj < %s -o %t.o
; RUN: llc -mtriple=i8086 < %s | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: llvm-objdump -d %t.o | FileCheck %s --check-prefix=OBJ
; RUN: llvm-objdump -d %t.mc.o | FileCheck %s --check-prefix=OBJ

define void @empty() {
; CHECK-LABEL: empty:
; CHECK:       ret
; OBJ-LABEL: <empty>:
; OBJ-NEXT:    c3{{.*}}ret
  ret void
}

define i16 @value() {
; CHECK-LABEL: value:
; CHECK:       mov ax, 4660
; CHECK-NEXT:  ret
; MIR:         %[[VAL:[0-9]+]]:gr16 = MOVri16 4660
; MIR-NEXT:    $ax = COPY %[[VAL]]
; MIR-NEXT:    RET implicit $ax
; OBJ-LABEL: <value>:
; OBJ-NEXT:    b8 34 12{{.*}}mov ax, 4660
; OBJ-NEXT:    c3{{.*}}ret
  ret i16 4660
}

define i16 @negative() {
; CHECK-LABEL: negative:
; CHECK:       mov ax, -1
; CHECK-NEXT:  ret
; OBJ-LABEL: <negative>:
; OBJ-NEXT:    b8 ff ff
; OBJ-NEXT:    c3{{.*}}ret
  ret i16 -1
}

define i16 @zero() {
; CHECK-LABEL: zero:
; CHECK:       mov ax, 0
; CHECK-NEXT:  ret
; OBJ-LABEL: <zero>:
; OBJ-NEXT:    b8 00 00
; OBJ-NEXT:    c3{{.*}}ret
  ret i16 0
}
