// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

// Checked arithmetic can fail without a C library. Let an application
// override the default DOS exit handler.
.weak __compilerrt_abort_impl, abort
.type abort, @function
.type __compilerrt_abort_impl, @function
__compilerrt_abort_impl:
abort:
  mov ax, 4c01h
  int 21h
.size abort, .-abort
.size __compilerrt_abort_impl, .-__compilerrt_abort_impl
