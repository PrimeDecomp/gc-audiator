// SPDX-License-Identifier: GPL-2.0-or-later
//
// The last steps of the tools that write programs.

#pragma once

#include "DspCompiler/CLibrary.hpp"
#include "DspCompiler/Object.hpp"

#include <string>
#include <vector>

namespace dsp::tools {

int PrintError(llvm::Error error); // returns the exit code

// The files to link: objects, libraries, and what is compiled on the way.
class CLinkInputs {
public:
  bool Add(const std::string& path); // false after an error, which has been printed
  void Add(SObject object) { mObjects.push_back(std::move(object)); }
  // Adds the SDK's library too, unless an option forbids it. Returns the exit code.
  int WriteProgram(const std::string& path);

private:
  std::vector< SObject > mObjects;
  std::vector< CLibrary > mLibraries;
};

} // namespace dsp::tools
