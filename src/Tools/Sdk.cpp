// SPDX-License-Identifier: GPL-2.0-or-later

#include "Sdk.hpp"

#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>

namespace dsp::tools {
namespace {

std::string FromProgram(const llvm::Twine& path) {
  static int sAnchor = 0;
  llvm::SmallString< 256 > result(llvm::sys::fs::getMainExecutable("", &sAnchor));
  llvm::sys::path::remove_filename(result);
  llvm::sys::path::append(result, path);
  return result.str().str();
}

} // namespace

std::string FindSdkHeaders() {
  const std::string installed = FromProgram("../share/gc-audiator/include");
  return llvm::sys::fs::is_directory(installed) ? installed : GC_AUDIATOR_SDK;
}

std::string FindSdkLibrary() {
  const std::string installed = FromProgram("../share/gc-audiator/lib/libdsp.a");
  return llvm::sys::fs::exists(installed) ? installed : FromProgram("libdsp.a");
}

std::string FindClangDirectory() {
  const std::string installed = FromProgram("../share/gc-audiator/clang");
  return llvm::sys::fs::is_directory(installed) ? installed : "";
}

} // namespace dsp::tools
