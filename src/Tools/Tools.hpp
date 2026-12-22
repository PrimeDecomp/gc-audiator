// SPDX-License-Identifier: GPL-2.0-or-later
//
// The programs that the driver can run.

#pragma once

#include <llvm/Support/CommandLine.h>

#include <array>

namespace dsp::tools {

struct STool {
  llvm::cl::SubCommand* mCommand;
  const char* mExecutable; // the file name that selects it
  int (*mRun)();           // returns the exit code
};

extern llvm::cl::SubCommand gCompileCommand;
int RunCompiler();
extern llvm::cl::SubCommand gLinkCommand;
int RunLinker();
extern llvm::cl::SubCommand gArchiveCommand;
int RunArchiver();
extern llvm::cl::SubCommand gIndexCommand;
int RunIndexer();
extern llvm::cl::SubCommand gObjcopyCommand;
int RunObjcopy();
extern llvm::cl::SubCommand gIrCommand;
int RunIrTool();

inline const std::array kTools{
    STool{&gCompileCommand, "gc-dspcc", RunCompiler},
    STool{&gLinkCommand, "gc-dspld", RunLinker},
    STool{&gArchiveCommand, "gc-dspar", RunArchiver},
    STool{&gIndexCommand, "gc-dspranlib", RunIndexer},
    STool{&gObjcopyCommand, "gc-dspobjcopy", RunObjcopy},
    STool{&gIrCommand, "gc-dspir", RunIrTool},
};

} // namespace dsp::tools
