// SPDX-License-Identifier: GPL-2.0-or-later

#include "Output.hpp"
#include "Tools.hpp"

namespace dsp::tools {

namespace cl = llvm::cl;

cl::SubCommand gLinkCommand("ld", "Link objects and libraries to a DSP program");

namespace {

cl::list< std::string > sInputs(cl::Positional, cl::OneOrMore,
                                cl::desc("<object and library files>"), cl::sub(gLinkCommand));
cl::opt< std::string >
    sOutput("o", cl::Required, cl::value_desc("file"),
            cl::desc("Program to write, as big-endian words, or as ELF if the name ends in .elf"),
            cl::sub(gLinkCommand));

} // namespace

int RunLinker() {
  CLinkInputs inputs;
  for (const std::string& path : sInputs) {
    if (!inputs.Add(path)) {
      return 1;
    }
  }

  return inputs.WriteProgram(sOutput);
}

} // namespace dsp::tools
