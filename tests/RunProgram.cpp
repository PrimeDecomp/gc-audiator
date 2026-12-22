// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs a DSP program in Dolphin's interpreter until it halts, then prints words of data memory.
// RunProgram PROGRAM ADDRESS COUNT [INTERVAL]
// With an interval, the CPU interrupts the DSP each time that many instructions have run.

#include "CDspMachine.hpp"

#include "Core/DSP/DSPCore.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

int main(int argc, char** argv) {
  if (argc != 4 && argc != 5) {
    std::fputs("usage: RunProgram PROGRAM ADDRESS COUNT [INTERVAL]\n", stderr);
    return 2;
  }

  std::ifstream file(argv[1], std::ios::binary);
  const std::vector< char > bytes(std::istreambuf_iterator< char >(file), {});
  std::vector< std::uint16_t > program;
  for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
    program.push_back(static_cast< std::uint16_t >(static_cast< std::uint8_t >(bytes[i]) << 8 |
                                                   static_cast< std::uint8_t >(bytes[i + 1])));
  }

  CDspMachine machine({}, {});
  DSP::SDSP& state = machine.State();
  machine.Load(program);
  machine.Analyze();
  for (std::uint16_t& word : std::span(state.dram, 0x1000)) {
    word = 0xdead; // hardware does not clear it either
  }

  state.pc = 0x10;
  constexpr int kLimit = 200'000'000;
  const long interval = argc == 5 ? std::strtol(argv[4], nullptr, 0) : 0;
  int steps = 0;
  while (!machine.IsHalted() && steps < kLimit) {
    machine.Step();
    ++steps;
    if (interval > 0 && steps % interval == 0 && state.IsSRFlagSet(DSP::SR_EXT_INT_ENABLE)) {
      state.SetException(DSP::ExceptionType::ExternalInterrupt);
      state.CheckExceptions();
    }
  }

  if (steps == kLimit) {
    std::fputs("the program does not end\n", stderr);
    return 1;
  }

  const long address = std::strtol(argv[2], nullptr, 0);
  const long count = std::strtol(argv[3], nullptr, 0);
  for (long i = 0; i < count; ++i) {
    std::printf("%04x\n", state.dram[(address + i) & 0xfff]);
  }

  std::fprintf(stderr, "%d instructions\n", steps);
  return 0;
}
