; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=i8086 -O0 -verify-machineinstrs %s -o - | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: cmp %t.o %t.mc.o
; RUN: llc -mtriple=i8086 -stop-after=finalize-isel %s -o - | FileCheck %s --check-prefix=MIR

define i32 @add_i32(i32 %a, i32 %b) {
; CHECK-LABEL: add_i32:
; CHECK:       add
; CHECK-COUNT-1: adc
; MIR-LABEL: name: add_i32
; MIR:       ADDrm16 {{.*}}implicit-def $cf
; MIR-NEXT:  ADCrm16 {{.*}}implicit $cf
  %v = add i32 %a, %b
  ret i32 %v
}

define i32 @sub_i32(i32 %a, i32 %b) {
; CHECK-LABEL: sub_i32:
; CHECK:       sub
; CHECK-COUNT-1: sbb
; MIR-LABEL: name: sub_i32
; MIR:       SUBrm16 {{.*}}implicit-def $cf
; MIR-NEXT:  SBBrm16 {{.*}}implicit $cf
  %v = sub i32 %a, %b
  ret i32 %v
}

define i32 @mul_i32(i32 %a, i32 %b) {
; CHECK-LABEL: mul_i32:
; CHECK:       call __mulsi3
; CHECK-NEXT:  add sp, 8
  %v = mul i32 %a, %b
  ret i32 %v
}

define i32 @sdiv_i32(i32 %a, i32 %b) {
; CHECK-LABEL: sdiv_i32:
; CHECK:       call __divsi3
; CHECK-NEXT:  add sp, 8
  %v = sdiv i32 %a, %b
  ret i32 %v
}

define i32 @udiv_i32(i32 %a, i32 %b) {
; CHECK-LABEL: udiv_i32:
; CHECK:       call __udivsi3
; CHECK-NEXT:  add sp, 8
  %v = udiv i32 %a, %b
  ret i32 %v
}

define i32 @srem_i32(i32 %a, i32 %b) {
; CHECK-LABEL: srem_i32:
; CHECK:       call __modsi3
; CHECK-NEXT:  add sp, 8
  %v = srem i32 %a, %b
  ret i32 %v
}

define i32 @urem_i32(i32 %a, i32 %b) {
; CHECK-LABEL: urem_i32:
; CHECK:       call __umodsi3
; CHECK-NEXT:  add sp, 8
  %v = urem i32 %a, %b
  ret i32 %v
}

define i32 @shl_i32(i32 %a, i32 %b) {
; CHECK-LABEL: shl_i32:
; CHECK:       call __ashlsi3
; CHECK-NEXT:  add sp, 6
  %v = shl i32 %a, %b
  ret i32 %v
}

define i32 @lshr_i32(i32 %a, i32 %b) {
; CHECK-LABEL: lshr_i32:
; CHECK:       call __lshrsi3
; CHECK-NEXT:  add sp, 6
  %v = lshr i32 %a, %b
  ret i32 %v
}

define i32 @ashr_i32(i32 %a, i32 %b) {
; CHECK-LABEL: ashr_i32:
; CHECK:       call __ashrsi3
; CHECK-NEXT:  add sp, 6
  %v = ashr i32 %a, %b
  ret i32 %v
}

define i16 @slt_i32(i32 %a, i32 %b) {
; CHECK-LABEL: slt_i32:
; CHECK:       jb
; CHECK:       jl
  %v = icmp slt i32 %a, %b
  %r = zext i1 %v to i16
  ret i16 %r
}

define i64 @add_i64(i64 %a, i64 %b) {
; CHECK-LABEL: add_i64:
; CHECK:       add
; CHECK-COUNT-3: adc
  %v = add i64 %a, %b
  ret i64 %v
}

define i64 @sub_i64(i64 %a, i64 %b) {
; CHECK-LABEL: sub_i64:
; CHECK:       sub
; CHECK-COUNT-3: sbb
  %v = sub i64 %a, %b
  ret i64 %v
}

define i64 @mul_i64(i64 %a, i64 %b) {
; CHECK-LABEL: mul_i64:
; CHECK:       call __muldi3
  %v = mul i64 %a, %b
  ret i64 %v
}

define i64 @sdiv_i64(i64 %a, i64 %b) {
; CHECK-LABEL: sdiv_i64:
; CHECK:       call __divdi3
  %v = sdiv i64 %a, %b
  ret i64 %v
}

define i64 @udiv_i64(i64 %a, i64 %b) {
; CHECK-LABEL: udiv_i64:
; CHECK:       call __udivdi3
  %v = udiv i64 %a, %b
  ret i64 %v
}

define i64 @srem_i64(i64 %a, i64 %b) {
; CHECK-LABEL: srem_i64:
; CHECK:       call __moddi3
  %v = srem i64 %a, %b
  ret i64 %v
}

define i64 @urem_i64(i64 %a, i64 %b) {
; CHECK-LABEL: urem_i64:
; CHECK:       call __umoddi3
  %v = urem i64 %a, %b
  ret i64 %v
}

define i64 @shl_i64(i64 %a, i64 %b) {
; CHECK-LABEL: shl_i64:
; CHECK:       call __ashldi3
  %v = shl i64 %a, %b
  ret i64 %v
}

define i64 @lshr_i64(i64 %a, i64 %b) {
; CHECK-LABEL: lshr_i64:
; CHECK:       call __lshrdi3
  %v = lshr i64 %a, %b
  ret i64 %v
}

define i64 @ashr_i64(i64 %a, i64 %b) {
; CHECK-LABEL: ashr_i64:
; CHECK:       call __ashrdi3
  %v = ashr i64 %a, %b
  ret i64 %v
}

define i16 @slt_i64(i64 %a, i64 %b) {
; CHECK-LABEL: slt_i64:
; CHECK:       jb
; CHECK:       jge
  %v = icmp slt i64 %a, %b
  %r = zext i1 %v to i16
  ret i16 %r
}
