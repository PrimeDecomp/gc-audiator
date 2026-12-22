// SPDX-License-Identifier: GPL-2.0-or-later

#include "SourceOptions.hpp"
#include "Tools.hpp"

#include <llvm/Support/raw_ostream.h>

namespace dsp::tools {

namespace cl = llvm::cl;

cl::SubCommand gIrCommand("ir", "Show the LLVM IR of a C or C++ file");

namespace {

cl::opt< std::string > sInput(cl::Positional, cl::Required, cl::desc("<source file>"),
                              cl::sub(gIrCommand));

} // namespace

int RunIrTool() {
  llvm::LLVMContext context;
  const auto module = CompileSource(sInput, context);
  if (!module) {
    return 1;
  }

  module->print(llvm::outs(), nullptr);
  return 0;
}

} // namespace dsp::tools
