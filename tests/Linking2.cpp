// SPDX-License-Identifier: GPL-2.0-or-later
#include "Linking.hpp"

uint16_t gShared = 5;
static uint16_t* volatile sPointer = &gShared; // an address in a variable

__attribute__((noinline)) static uint16_t Step() { return gShared; }

uint16_t Second(uint16_t value) {
  gShared += value;
  return Twice(value) + Step() / *sPointer * gShared;
}
