//===-- I8086MCTargetDesc.h - Intel 8086 target ---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_I8086_MCTARGETDESC_I8086MCTARGETDESC_H
#define LLVM_LIB_TARGET_I8086_MCTARGETDESC_I8086MCTARGETDESC_H

#define GET_REGINFO_ENUM
#include "I8086GenRegisterInfo.inc"
#define GET_INSTRINFO_ENUM
#include "I8086GenInstrInfo.inc"
#define GET_SUBTARGETINFO_ENUM
#include "I8086GenSubtargetInfo.inc"

#endif
