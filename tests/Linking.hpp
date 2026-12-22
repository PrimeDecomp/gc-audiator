// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdint.h>

[[dsp::port(0x0800)]] extern volatile uint16_t gResults[5];
extern uint16_t gShared;

uint16_t Second(uint16_t value);
__attribute__((noinline)) inline uint16_t Twice(uint16_t value) { return value * 2; }
