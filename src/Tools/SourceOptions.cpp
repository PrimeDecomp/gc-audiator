// SPDX-License-Identifier: GPL-2.0-or-later

#include "SourceOptions.hpp"

#include "Sdk.hpp"
#include "Tools.hpp"

#include <llvm/Support/raw_ostream.h>

namespace dsp::tools {
namespace {

namespace cl = llvm::cl;

cl::list< std::string > sIncludePaths("I", cl::Prefix, cl::value_desc("folder"),
                                      cl::desc("Add an include folder"), cl::sub(gCompileCommand),
                                      cl::sub(gIrCommand));
cl::list< std::string > sDefines("D", cl::Prefix, cl::value_desc("name[=value]"),
                                 cl::desc("Define a macro"), cl::sub(gCompileCommand),
                                 cl::sub(gIrCommand));
cl::opt< char > sOptimization("O", cl::Prefix, cl::init('2'), cl::value_desc("level"),
                              cl::desc("Optimization level: 0, 1, 2, 3, s or z (default 2)"),
                              cl::sub(gCompileCommand), cl::sub(gIrCommand));

} // namespace

std::unique_ptr< llvm::Module > CompileSource(const std::string& path, llvm::LLVMContext& context) {
  if (!llvm::StringRef("0123sz").contains(sOptimization)) {
    llvm::errs() << "error: -O must be 0, 1, 2, 3, s or z\n";
    return nullptr;
  }

  SFrontendOptions options{
      .mIncludePaths = {sIncludePaths.begin(), sIncludePaths.end()},
      .mDefines = {sDefines.begin(), sDefines.end()},
      .mOptimization = std::string(1, sOptimization),
  };

  options.mIncludePaths.push_back(FindSdkHeaders());
  options.mClangDirectory = FindClangDirectory();
  return CompileToIr(path, options, context);
}

} // namespace dsp::tools
