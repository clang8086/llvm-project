//===- I8086.cpp - Intel 8086 C ABI ---------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABIInfoImpl.h"
#include "TargetInfo.h"

using namespace clang;
using namespace clang::CodeGen;

namespace {
// The default ABI already uses indirect aggregate returns and byval arguments.
// A va_list walks the same word-aligned slots as ordinary arguments.
class I8086ABIInfo final : public DefaultABIInfo {
public:
  using DefaultABIInfo::DefaultABIInfo;

  RValue EmitVAArg(CodeGenFunction &CGF, Address VAListAddr, QualType Ty,
                   AggValueSlot Slot) const override {
    // Even an empty GNU struct occupies one word (CCPassByVal<2, 2>).
    auto Info = getContext().getTypeInfoInChars(Ty);
    if (Info.Width.isZero())
      Info.Width = CharUnits::fromQuantity(2);
    return emitVoidPtrVAArg(CGF, VAListAddr, Ty, /*IsIndirect=*/false,
                            Info,
                            CharUnits::fromQuantity(2),
                            /*AllowHigherAlign=*/false, Slot);
  }
};

} // namespace

std::unique_ptr<TargetCodeGenInfo>
CodeGen::createI8086TargetCodeGenInfo(CodeGenModule &CGM) {
  return std::make_unique<TargetCodeGenInfo>(
      std::make_unique<I8086ABIInfo>(CGM.getTypes()));
}
