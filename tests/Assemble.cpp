// SPDX-License-Identifier: GPL-2.0-or-later
//
// Assembles a file with gc-dspassembler's library: Assemble SOURCE -o PROGRAM

#include "DspAssembler/Assembler.hpp"

#include <cstdio>
#include <fstream>
#include <string_view>

int main(int argc, char** argv) {
  if (argc != 4 || std::string_view(argv[2]) != "-o") {
    std::fputs("usage: Assemble SOURCE -o PROGRAM\n", stderr);
    return 2;
  }

  const dsp::SAssembly assembly = dsp::AssembleFile(argv[1]);
  if (!assembly.mOk) {
    std::fputs("the source has errors\n", stderr);
    return 1;
  }

  std::ofstream file(argv[3], std::ios::binary);
  for (const dsp::u16 word : assembly.mCode) {
    file.put(static_cast< char >(word >> 8)).put(static_cast< char >(word));
  }

  return file.good() ? 0 : 1;
}
