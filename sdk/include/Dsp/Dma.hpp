// SPDX-License-Identifier: GPL-2.0-or-later
//
// Dma.h for C++.

#pragma once

#include "Dsp/Dma.h"
#include "Dsp/Ports.hpp"

namespace dsp {

inline void StartDma(EDmaControl control, uint32_t mainMemory, uint16_t dspAddress,
                     uint16_t length) {
  DspStartDma(control, mainMemory, dspAddress, length);
}
inline void WaitForDma() { DspWaitForDma(); }
inline void ReadMainMemory(void* to, uint32_t from, uint16_t length) {
  DspReadMainMemory(to, from, length);
}
inline void WriteMainMemory(uint32_t to, const void* from, uint16_t length) {
  DspWriteMainMemory(to, from, length);
}

} // namespace dsp
