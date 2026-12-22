// SPDX-License-Identifier: GPL-2.0-or-later
//
// Checks that Clang sees the DSP's types. Compiled by gc-dspir, not for this computer.

#include <stddef.h>
#include <stdint.h>

#ifndef __GC_DSP__
#error "__GC_DSP__ is not defined"
#endif
static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__);
static_assert(sizeof(int) == 2 && sizeof(long) == 4 && sizeof(long long) == 8);
static_assert(sizeof(void*) == 2 && sizeof(size_t) == 2 && sizeof(ptrdiff_t) == 2);
static_assert(sizeof(int32_t) == 4 && alignof(int32_t) == 2 && alignof(int64_t) == 2);

struct SVoice {
  int16_t mGain;
  int32_t mPosition;
  int16_t* mOutput;
};
static_assert(sizeof(SVoice) == 8);

extern "C" void Mix(SVoice* voice, const int16_t* input, int count) {
  for (int i = 0; i < count; ++i) {
    voice->mOutput[i] += int16_t((int32_t(input[i]) * voice->mGain) >> 15);
  }
}
