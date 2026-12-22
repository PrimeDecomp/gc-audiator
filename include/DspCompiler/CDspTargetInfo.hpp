// SPDX-License-Identifier: GPL-2.0-or-later
//
// Tells Clang about the DSP: sizes of types, byte order and predefined macros.
//
// The DSP addresses memory in 16-bit words, and Clang only knows 8-bit bytes. For Clang, a data
// pointer converted to an integer is therefore a byte address, twice the word address modulo 2^16.
// Converting back is an arithmetic shift right by 1. This covers the words 0-0x3fff and
// 0xc000-0xffff, which hold all of data memory and the hardware registers.

#pragma once

#include <clang/Basic/TargetInfo.h>

namespace dsp {

class CDspTargetInfo final : public clang::TargetInfo {
public:
  // Clang gives target options only to the targets it creates, so this starts from one of those.
  explicit CDspTargetInfo(const clang::TargetInfo& stock);

  void getTargetDefines(const clang::LangOptions& options,
                        clang::MacroBuilder& builder) const override;
  llvm::SmallVector< clang::Builtin::InfosShard > getTargetBuiltins() const override { return {}; }
  BuiltinVaListKind getBuiltinVaListKind() const override { return VoidPtrBuiltinVaList; }
  bool validateAsmConstraint(const char*& name, ConstraintInfo& info) const override {
    return false;
  }

  std::string_view getClobbers() const override { return ""; }
  llvm::ArrayRef< const char* > getGCCRegNames() const override { return {}; }
  llvm::ArrayRef< GCCRegAlias > getGCCRegAliases() const override { return {}; }
};

} // namespace dsp
