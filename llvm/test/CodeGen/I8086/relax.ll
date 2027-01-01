; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs -filetype=obj %s -o %t.o
; RUN: llc -mtriple=i8086 -O2 -verify-machineinstrs -enable-new-pm %s -o - | llvm-mc -triple=i8086 -filetype=obj -o %t.mc.o
; RUN: cmp %t.o %t.mc.o
; RUN: llvm-objdump -d %t.o | FileCheck %s

; The forward branch skips 128 bytes. Both branches need a short
; inverted condition over a three-byte near jump.
; CHECK-LABEL: <forward>:
; CHECK:       75 03
; CHECK-NEXT:  {{.*}}e9 80 00
; CHECK-LABEL: <backward>:
; CHECK:       74 03
; CHECK-NEXT:  {{.*}}e9 {{..}} ff

@data = external global [256 x i16]
define i16 @forward(i16 %n) {
  %c = icmp eq i16 %n, 0
  br i1 %c, label %end, label %body
body:
  store volatile i16 0, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 0)
  store volatile i16 1, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 1)
  store volatile i16 2, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 2)
  store volatile i16 3, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 3)
  store volatile i16 4, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 4)
  store volatile i16 5, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 5)
  store volatile i16 6, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 6)
  store volatile i16 7, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 7)
  store volatile i16 8, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 8)
  store volatile i16 9, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 9)
  store volatile i16 10, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 10)
  store volatile i16 11, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 11)
  store volatile i16 12, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 12)
  store volatile i16 13, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 13)
  store volatile i16 14, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 14)
  store volatile i16 15, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 15)
  br label %end
end:
  ret i16 %n
}
define i16 @backward(i16 %n) {
  br label %body
body:
  %v = phi i16 [ %n, %0 ], [ %next, %body ]
  store volatile i16 0, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 0)
  store volatile i16 1, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 1)
  store volatile i16 2, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 2)
  store volatile i16 3, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 3)
  store volatile i16 4, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 4)
  store volatile i16 5, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 5)
  store volatile i16 6, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 6)
  store volatile i16 7, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 7)
  store volatile i16 8, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 8)
  store volatile i16 9, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 9)
  store volatile i16 10, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 10)
  store volatile i16 11, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 11)
  store volatile i16 12, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 12)
  store volatile i16 13, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 13)
  store volatile i16 14, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 14)
  store volatile i16 15, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 15)
  store volatile i16 16, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 16)
  store volatile i16 17, ptr getelementptr ([256 x i16], ptr @data, i16 0, i16 17)
  %next = sub i16 %v, 1
  %done = icmp eq i16 %next, 0
  br i1 %done, label %end, label %body
end:
  ret i16 %n
}
