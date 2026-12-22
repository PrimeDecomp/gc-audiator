// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/CDspTargetInfo.hpp"

#include <clang/Basic/MacroBuilder.h>

namespace dsp {

CDspTargetInfo::CDspTargetInfo(const clang::TargetInfo& stock) : TargetInfo(stock) {
  BigEndian = true;
  TLSSupported = false;
  IntWidth = IntAlign = 16;
  LongWidth = 32;
  LongLongWidth = 64;
  PointerWidth = 16;
  // Everything larger than a word is made of words.
  LongAlign = LongLongAlign = PointerAlign = SuitableAlign = 16;
  SizeType = UnsignedInt;
  PtrDiffType = IntPtrType = SignedInt;
  resetDataLayout("E-p:16:16-i32:16-i64:16-n16:40-S16");
}

void CDspTargetInfo::getTargetDefines(const clang::LangOptions&,
                                      clang::MacroBuilder& builder) const {
  builder.defineMacro("__GC_DSP__");
}

} // namespace dsp
