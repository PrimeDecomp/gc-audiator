// SPDX-License-Identifier: GPL-2.0-or-later
//
// A program that controls every register. Registers.cmake has the instructions that it must become.

#include <Dsp/Dsp.hpp>

using namespace dsp;

[[dsp::code(0)]] extern const uint16_t kVectors[2] = {0x1234, 0x5678};

void WaitForMail();

[[dsp::entry]] void Start() {
  Set40();
  rCR = 0xff;
  do {
    WaitForMail();
    rIX1 = gCMBL;
  } while (rACC1 != Middle(0xabcd));
  rAC0M = rAC1M;
  rAC0M = rAC0M | 0x10;
  if (rAC0M & 4) {
    rom::Reset();
  }

  gDMBH = 0x8001;
  gDMBL = rAC0M;
  gDSPA = rAX0L;
}

__attribute__((noinline)) void WaitForMail() {
  do {
    rAC1M = gCMBH;
  } while (!(rAC1M & 0x8000));
}
