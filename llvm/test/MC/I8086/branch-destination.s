; RUN: split-file %s %t
; RUN: llvm-mc -triple=i8086 -filetype=obj %t/valid.s -o %t.o
; RUN: llvm-readobj -r %t.o | FileCheck %s
; RUN: not llvm-mc -triple=i8086 -filetype=obj %t/known.s -o %t.o 2>&1 | FileCheck %s --check-prefix=KNOWN
; RUN: not llvm-mc -triple=i8086 -filetype=obj %t/late.s -o %t.o 2>&1 | FileCheck %s --check-prefix=LATE

; Absolute destinations include both signed and unsigned 16-bit values.
; The two-byte next-IP bias is already included in the addends.
; CHECK-COUNT-3: R_8086_PC16 - 0xFFFF7FFE
; CHECK-COUNT-3: R_8086_PC16 - 0xFFFD
; KNOWN-COUNT-4: error: branch destination out of range
; LATE-COUNT-5: error: branch destination out of range

;--- valid.s
.set low, -32768
.set high, 65535
call -32768
call low
call later_low
jmp near 65535
jmp near high
jmp near later_high
.set later_low, -32768
.set later_high, 65535

;--- known.s
.set low, -32769
.set high, 65536
call -32769
jmp near 65536
call high
jmp near low

;--- late.s
call low
jmp near high
call wrapped
jmp low
jne high
.set low, -32769
.set high, 65536
.set wrapped, 65541
