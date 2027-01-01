// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

// (a0 + 65536*a1) * (b0 + 65536*b1) modulo 2^32.
// Only the low words of the two cross products contribute to DX.
.globl __mulsi3
.type __mulsi3, @function
__mulsi3:
  push bp
  mov bp, sp
  mov ax, [bp+4]
  mul word [bp+10]
  mov cx, ax
  mov ax, [bp+6]
  mul word [bp+8]
  add cx, ax
  mov ax, [bp+4]
  mul word [bp+8]
  add dx, cx
  pop bp
  ret
.size __mulsi3, .-__mulsi3
