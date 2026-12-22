// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/SProgram.hpp"
#include "Output.hpp"
#include "Tools.hpp"

namespace dsp::tools {

namespace cl = llvm::cl;

cl::SubCommand gObjcopyCommand("objcopy", "Convert a linked ELF file to a raw binary");

namespace {

cl::opt< std::string > sInput(cl::Positional, cl::Required, cl::desc("<program.elf>"),
                              cl::sub(gObjcopyCommand));
cl::opt< std::string > sOutput(cl::Positional, cl::Required, cl::desc("<program.bin>"),
                               cl::sub(gObjcopyCommand));

} // namespace

int RunObjcopy() {
  auto program = ReadElf(sInput);
  if (!program) {
    return PrintError(program.takeError());
  }

  llvm::Error error = WriteFile(sOutput, MakeBinary(*program));
  return error ? PrintError(std::move(error)) : 0;
}

} // namespace dsp::tools
