// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs the tool that the program's file name asks for (such as gc-dspir), or the one named by the
// first argument.

#include "Tools/Tools.hpp"

#include <llvm/Support/InitLLVM.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <string>
#include <vector>

int main(int argc, char** argv) {
  const llvm::InitLLVM init(argc, argv);
  llvm::cl::SetVersionPrinter(
      [](llvm::raw_ostream& out) { out << "gc-audiator " GC_AUDIATOR_VERSION "\n"; });

  std::vector< const char* > arguments(argv, argv + argc);
  std::string command;
  const llvm::StringRef executable = argc > 0 ? llvm::sys::path::stem(argv[0]) : "";
  const auto named =
      std::ranges::find(dsp::tools::kTools, executable, &dsp::tools::STool::mExecutable);
  if (named != dsp::tools::kTools.end()) {
    command = named->mCommand->getName().str();
    arguments.insert(arguments.begin() + 1, command.c_str());
  }

  llvm::cl::ParseCommandLineOptions(static_cast< int >(arguments.size()), arguments.data(),
                                    "A C and C++ compiler for the GameCube and Wii audio DSP\n");

  for (const dsp::tools::STool& tool : dsp::tools::kTools) {
    if (*tool.mCommand) {
      return tool.mRun();
    }
  }

  llvm::errs() << "error: name a tool, for example: gc-audiator ir mix.cpp\n";
  return 1;
}
