// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

// The count is a 16-bit int. The 8086 supports one-bit shifts and
// shifts by CL, but only the former can propagate carry between words.
.globl __ashlsi3, __lshrsi3, __ashrsi3
.type __ashlsi3, @function
__ashlsi3:
  push bp
  mov bp, sp
  mov ax, [bp+4]
  mov dx, [bp+6]
  mov cx, [bp+8]
  jcxz .LleftDone
.Lleft:
  shl ax, 1
  rcl dx, 1
  loop .Lleft
.LleftDone:
  pop bp
  ret
.size __ashlsi3, .-__ashlsi3

.type __lshrsi3, @function
__lshrsi3:
  push bp
  mov bp, sp
  mov ax, [bp+4]
  mov dx, [bp+6]
  mov cx, [bp+8]
  jcxz .LrightDone
.Lright:
  shr dx, 1
  rcr ax, 1
  loop .Lright
.LrightDone:
  pop bp
  ret
.size __lshrsi3, .-__lshrsi3

.type __ashrsi3, @function
__ashrsi3:
  push bp
  mov bp, sp
  mov ax, [bp+4]
  mov dx, [bp+6]
  mov cx, [bp+8]
  jcxz .LarithmeticDone
.Larithmetic:
  sar dx, 1
  rcr ax, 1
  loop .Larithmetic
.LarithmeticDone:
  pop bp
  ret
.size __ashrsi3, .-__ashrsi3
