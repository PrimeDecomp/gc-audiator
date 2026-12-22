// SPDX-License-Identifier: GPL-2.0-or-later
//
// The interrupt handler uses the same functions as the program that it interrupts, and must not
// change what that computes.

#include "Result.hpp"

static volatile uint32_t gSeed = 0x1234567;

static NOINLINE uint32_t Scramble(uint32_t value, uint16_t divisor) {
  return value * 0x19660d + value / divisor + (value >> 7);
}

#ifdef __GC_DSP__
static volatile uint32_t gInterruptions = 99;

[[dsp::interrupt("cpu_mail")]] static void OnMail() {
  gInterruptions = Scramble(gInterruptions, 13);
}
#endif

void Test() {
  uint32_t value = gSeed;
  for (uint16_t i = 1; i < 60; ++i) {
    value = Scramble(value, i);
    Result(value);
  }
#ifdef __GC_DSP__
  Result(gInterruptions != 99); // the handler did run
#else
  Result(1);
#endif
}
