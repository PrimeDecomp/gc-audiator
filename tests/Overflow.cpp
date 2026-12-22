// SPDX-License-Identifier: GPL-2.0-or-later
//
// Tests for overflow, which LLVM makes one operation with two results.

#include "Result.hpp"

static uint32_t gWide[4] = {1, 0xfffffffe, 0x12345678, 0x89abcdef};

template < typename T >
static NOINLINE void Overflow(T a, T b) {
  T result;
  Result(__builtin_add_overflow(a, b, &result));
  Result(uint32_t(result));
  Result(__builtin_sub_overflow(a, b, &result));
  Result(uint32_t(result));
}

template < typename T >
static NOINLINE void ProductOverflow(T a, T b) {
  T result;
  Result(__builtin_mul_overflow(a, b, &result));
  Result(uint32_t(result));
}

void Test() {
  for (uint16_t i = 0; i < 4; ++i) {
    const uint32_t a = gWide[i];
    const uint32_t b = gWide[3 - i];
    Overflow< uint32_t >(a, b);
    Overflow< int32_t >(int32_t(a), int32_t(b));
    ProductOverflow< uint32_t >(a, i);
    ProductOverflow< uint16_t >(uint16_t(a), uint16_t(b));
  }
}
