//===--- I8086.h - Intel 8086 target information --------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_BASIC_TARGETS_I8086_H
#define LLVM_CLANG_LIB_BASIC_TARGETS_I8086_H

#include "clang/Basic/MacroBuilder.h"
#include "clang/Basic/TargetInfo.h"

namespace clang::targets {
class LLVM_LIBRARY_VISIBILITY I8086TargetInfo final : public TargetInfo {
public:
  explicit I8086TargetInfo(const llvm::Triple &Triple) : TargetInfo(Triple) {
    TLSSupported = false;
    HasMustTail = false;
    IntWidth = IntAlign = 16;
    LongWidth = 32;
    LongLongWidth = 64;
    LongAlign = LongLongAlign = 16;
    FloatWidth = 32;
    FloatAlign = 16;
    DoubleWidth = LongDoubleWidth = 64;
    DoubleAlign = LongDoubleAlign = 16;
    PointerWidth = PointerAlign = 16;
    SuitableAlign = 16;
    DefaultAlignForAttributeAligned = 16;
    MaxVectorAlign = 16;
    SizeType = UnsignedInt;
    IntMaxType = Int64Type = SignedLongLong;
    IntPtrType = PtrDiffType = SignedInt;
    WCharType = WIntType = UnsignedShort;
    Char32Type = UnsignedLong;
    SigAtomicType = SignedInt;
    resetDataLayout();
  }

  void getTargetDefines(const LangOptions &Opts,
                        MacroBuilder &Builder) const override {
    Builder.defineMacro("__i8086__");
    Builder.defineMacro("__I8086__");
    if (Opts.C11) {
      Builder.defineMacro("__STDC_NO_ATOMICS__");
      Builder.defineMacro("__STDC_NO_THREADS__");
    }
  }
  llvm::SmallVector<Builtin::InfosShard> getTargetBuiltins() const override {
    return {};
  }
  bool allowsLargerPreferedTypeAlignment() const override { return false; }
  bool hasFeature(StringRef Feature) const override {
    return Feature == "i8086";
  }
  ArrayRef<const char *> getGCCRegNames() const override {
    static const char *const Names[] = {
        "ax", "bx", "cx", "dx", "si", "di", "bp", "sp", "cs", "ds",
        "es", "ss", "al", "ah", "bl", "bh", "cl", "ch", "dl", "dh"};
    return Names;
  }
  ArrayRef<GCCRegAlias> getGCCRegAliases() const override { return {}; }
  bool validateAsmConstraint(const char *&, ConstraintInfo &) const override {
    return false;
  }
  std::string_view getClobbers() const override { return "~{flags},~{cf}"; }
  BuiltinVaListKind getBuiltinVaListKind() const override {
    return CharPtrBuiltinVaList;
  }
};
} // namespace clang::targets
#endif
