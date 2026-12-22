// SPDX-License-Identifier: GPL-2.0-or-later
//
// The options of the tools that read C or C++.

#pragma once

#include "DspCompiler/Frontend.hpp"

#include <memory>
#include <string>

namespace dsp::tools {

// Returns null after an error, which has been printed.
std::unique_ptr< llvm::Module > CompileSource(const std::string& path, llvm::LLVMContext& context);

} // namespace dsp::tools
