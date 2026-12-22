// SPDX-License-Identifier: GPL-2.0-or-later
//
// Lets a test give its results in the same way on the DSP and on this computer. The DSP's int has
// 16 bits, so tests convert explicitly wherever the size of int would change a result.

#pragma once

#include <stdint.h>

constexpr uint16_t kResultCount = 0x200;

#ifdef __GC_DSP__
#define NOINLINE __attribute__((noinline))
[[dsp::port(0xc00)]] extern volatile uint16_t gResults[kResultCount];
#else
#include <stdio.h>
#define NOINLINE __attribute__((noinline))
static uint16_t gResults[kResultCount];
#endif

static uint16_t gNextResult;

static NOINLINE void Result(uint32_t value) {
  gResults[gNextResult++] = uint16_t(value >> 16);
  gResults[gNextResult++] = uint16_t(value);
}

void Test();

int main() {
  for (uint16_t i = 0; i < kResultCount; ++i) {
    gResults[i] = 0;
  }

  Test();
#ifndef __GC_DSP__
  for (uint16_t result : gResults) {
    printf("%04x\n", result);
  }
#endif
  return 0;
}
