// SPDX-License-Identifier: GPL-2.0-or-later
//
// Turns C and C++ source into LLVM IR for the DSP, with Clang.

#pragma once

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <memory>
#include <string>
#include <vector>

namespace dsp {

struct SFrontendOptions {
  std::vector< std::string > mIncludePaths;
  std::vector< std::string > mDefines;
  std::string mOptimization = "2"; // as in -O2
  // With Clang's own headers, such as stdint.h. Empty for those of the LLVM this was built with.
  std::string mClangDirectory{};
};

// Returns null if the source has errors, which Clang prints to stderr.
std::unique_ptr< llvm::Module >
CompileToIr(const std::string& path, const SFrontendOptions& options, llvm::LLVMContext& context);

} // namespace dsp
