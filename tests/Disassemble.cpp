// SPDX-License-Identifier: GPL-2.0-or-later
//
// Does what gc-dspdis -x does, with gc-dspassembler's library: Disassemble PROGRAM -o SOURCE

#include "DspAssembler/Disassembler.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char** argv) {
  if (argc != 4 || std::string_view(argv[2]) != "-o") {
    std::fputs("usage: Disassemble PROGRAM -o SOURCE\n", stderr);
    return 2;
  }

  std::ifstream input(argv[1], std::ios::binary);
  const std::string bytes(std::istreambuf_iterator< char >(input), {});
  std::vector< dsp::u16 > code;
  for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
    code.push_back(static_cast< dsp::u16 >(static_cast< unsigned char >(bytes[i]) << 8 |
                                           static_cast< unsigned char >(bytes[i + 1])));
  }

  std::ofstream file(argv[3]);
  file << dsp::Disassemble(code, {.mShowHex = true});
  return file.good() ? 0 : 1;
}
