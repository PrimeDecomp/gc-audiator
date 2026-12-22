// SPDX-License-Identifier: GPL-2.0-or-later

#include "Result.hpp"

static volatile int32_t gValues[] = {1, -2, 7, 0x12345678, -0x7654321, 0x7fffffff};

void Test() {
  for (volatile int32_t& left : gValues) {
    for (volatile int32_t& right : gValues) {
      const int32_t a = left;
      const int32_t b = right;
      Result(uint32_t(a / b));
      Result(uint32_t(a % b));
      Result(uint32_t(a) / uint32_t(b));
      Result(uint32_t(a) % uint32_t(b));
      Result(uint16_t(uint16_t(a) / uint16_t(uint16_t(b) | 1)));
      Result(uint16_t(int16_t(int16_t(a >> 2) / int16_t(int16_t(b) | 1))));
    }
  }
}
