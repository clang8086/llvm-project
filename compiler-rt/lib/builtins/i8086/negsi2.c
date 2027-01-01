// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "../int_lib.h"

COMPILER_RT_ABI si_int __negsi2(si_int a) { return -(su_int)a; }
