// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs Sdk.cpp in Dolphin's interpreter, sends and receives its mail, and checks what it does.

#include "CDspMachine.hpp"

#include "Core/DSP/DSPCore.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {

bool sHasFailed = false;

void Check(const std::string& name, std::uint32_t actual, std::uint32_t expected) {
  if (actual != expected) {
    std::fprintf(stderr, "%s: %08x, not %08x\n", name.c_str(), actual, expected);
    sHasFailed = true;
  }
}

} // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::fputs("usage: RunSdk PROGRAM\n", stderr);
    return 2;
  }

  std::ifstream file(argv[1], std::ios::binary);
  const std::vector< char > bytes(std::istreambuf_iterator< char >(file), {});
  std::vector< std::uint16_t > program;
  for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
    program.push_back(static_cast< std::uint16_t >(static_cast< std::uint8_t >(bytes[i]) << 8 |
                                                   static_cast< std::uint8_t >(bytes[i + 1])));
  }

  constexpr std::uint32_t kBlock = 0x2000;
  CDspMachine machine({}, {});
  DSP::SDSP& state = machine.State();
  machine.Load(program);
  machine.Analyze();
  for (std::uint32_t i = 0; i < 8; ++i) {
    machine.mMainMemory[kBlock + i * 2] = static_cast< std::uint8_t >(0x80 + i);
    machine.mMainMemory[kBlock + i * 2 + 1] = static_cast< std::uint8_t >(i);
  }

  // Where the block is, then the ten mails that name the next program.
  const std::uint32_t toDsp[] = {kBlock, 0,      0,          0,      0x01234560, 0x0400,
                                 0x0010, 0x0123, 0x00abcde0, 0x0080, 0x0200};
  std::size_t next = 0;
  std::vector< std::uint32_t > fromDsp;
  state.pc = 0x10;
  int steps = 0;
  while (state.pc != 0x80b5 && !machine.IsHalted() && steps++ < 1'000'000) {
    machine.Step();
    // Once in a while, so that the DSP has to wait.
    if (steps % 200 == 0) {
      if (next < std::size(toDsp) && !(state.PeekMailbox(DSP::Mailbox::CPU) & 0x80000000)) {
        state.WriteMailboxHigh(DSP::Mailbox::CPU, static_cast< std::uint16_t >(toDsp[next] >> 16));
        state.WriteMailboxLow(DSP::Mailbox::CPU, static_cast< std::uint16_t >(toDsp[next]));
        ++next;
      }

      if (state.PeekMailbox(DSP::Mailbox::DSP) & 0x80000000) {
        fromDsp.push_back(state.PeekMailbox(DSP::Mailbox::DSP) & 0x7fffffff);
        state.ReadMailboxLow(DSP::Mailbox::DSP);
      }
    }
  }

  Check("program counter", state.pc, 0x80b5);
  Check("mails", static_cast< std::uint32_t >(fromDsp.size()), 2);
  if (fromDsp.size() == 2) {
    Check("first mail", fromDsp[0], 0x1234abcd);
    Check("second mail", fromDsp[1], 1);
  }

  const std::uint32_t expected[] = {0x80008101, 0x80008101, 0x82028303, 0x84048505,  // moved
                                    0x80008101, 0x82028303, 0x84048505, 0x86068707,  // copied
                                    0x5a5a5a5a, 0x5a5a5a5a, 0x5a5a5a5a, 0x5a5a5a5a}; // filled
  for (std::uint32_t i = 0; i < std::size(expected); ++i) {
    Check("block " + std::to_string(i), machine.Read32(kBlock + 0x100 + i * 4), expected[i]);
  }

  Check("IX0", state.r.ix[0], 0x0123);
  Check("IX1", state.r.ix[1], 0x4560);
  Check("IX2", state.r.ix[2], 0x0010);
  Check("IX3", state.r.ix[3], 0x0400);
  Check("AR0", state.r.ar[0], 0x0123);
  Check("AX0", state.r.ax[0].val, 0x00abcde0);
  Check("AX1", state.r.ax[1].val, 0x02000080);
  return sHasFailed;
}
