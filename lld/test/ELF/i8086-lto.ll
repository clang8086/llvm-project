; REQUIRES: i8086
; RUN: llvm-as %s -o %t.o
; RUN: ld.lld %t.o -o %t.com
; RUN: %python -c "assert open(r'%t.com','rb').read() == bytes.fromhex('b8 2a 00 c3')"

target triple = "i8086-unknown-none"
target datalayout = "e-m:e-p:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

define i16 @_start() {
  ret i16 42
}
