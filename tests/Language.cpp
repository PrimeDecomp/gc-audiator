// SPDX-License-Identifier: GPL-2.0-or-later
//
// Uses the parts of C++ that programs for the DSP are likely to need.

#include "Result.hpp"

struct SVoice {
  int16_t mGain;
  uint32_t mPosition;
  const int16_t* mSource;
  int16_t mHistory[2];
};

static const int16_t kWave[8] = {0, 12000, 32767, 12000, 0, -12000, -32768, -12000};
static int16_t gMix[16];
static int32_t gWide[4] = {1, -2, 0x12345678, -0x7654321};
static SVoice gVoices[2] = {{16384, 0, kWave, {1, 2}}, {-8192, 3, kWave + 2, {3, 4}}};

static NOINLINE void Mix(SVoice& voice, int16_t* output, uint16_t count) {
  for (uint16_t i = 0; i < count; ++i) {
    const int16_t sample = voice.mSource[voice.mPosition % 4];
    output[i] = int16_t(output[i] + ((int32_t(sample) * voice.mGain) >> 16));
    voice.mPosition += 1;
    voice.mHistory[0] = voice.mHistory[1];
    voice.mHistory[1] = sample;
  }
}

static NOINLINE int16_t Choose(int16_t which) {
  switch (which) {
  case 0:
    return 100;
  case 1:
    return -7;
  case 5:
    return int16_t(which * 3);
  case -9:
    return 9;
  default:
    return int16_t(which - 1);
  }
}

static NOINLINE void Swap(int16_t* values, uint16_t rounds) {
  int16_t a = values[0];
  int16_t b = values[1];
  int32_t c = 5;
  for (uint16_t i = 0; i < rounds; ++i) {
    const int16_t old = a;
    a = b;
    b = old;
    c = c * 3 - a;
  }

  values[0] = a;
  values[1] = b;
  Result(uint32_t(c));
}

static NOINLINE SVoice Louder(SVoice voice) {
  voice.mGain = int16_t(voice.mGain / 2);
  voice.mPosition ^= 0x8001ffff;
  return voice;
}

static NOINLINE bool IsBetween(int32_t value, int32_t low, int32_t high) {
  return value >= low && value < high;
}

class CCounter {
public:
  explicit CCounter(uint16_t step) : mStep(step) {}
  uint32_t Next() { return mTotal += mStep; }

private:
  uint16_t mStep;
  uint32_t mTotal = 0xfffe;
};

void Test() {
  for (SVoice& voice : gVoices) {
    Mix(voice, gMix, 16);
    Result(voice.mPosition);
    Result(uint16_t(voice.mHistory[0]));
  }

  for (int16_t sample : gMix) {
    Result(uint32_t(int32_t(sample)));
  }

  for (int16_t i = -10; i < 8; ++i) {
    Result(uint32_t(int32_t(Choose(i))));
  }

  int16_t pair[2] = {11, 22};
  Swap(pair, 7);
  Result(uint16_t(pair[0]));

  const SVoice louder = Louder(gVoices[1]);
  Result(uint16_t(louder.mGain));
  Result(louder.mPosition);
  Result(uint16_t(louder.mHistory[1]));
  Result(uint16_t(louder.mSource - kWave));

  CCounter counter(3);
  for (uint16_t i = 0; i < 3; ++i) {
    Result(counter.Next());
  }

  for (uint16_t i = 0; i < 4; ++i) {
    for (uint16_t j = 0; j < 4; ++j) {
      const int32_t a = gWide[i];
      const int32_t b = gWide[j];
      Result(uint32_t(a) * uint32_t(b));
      Result(IsBetween(a, b, 0x10000));
      Result(a < b ? uint32_t(a) >> i : uint32_t(b) << j);
    }
  }
}
