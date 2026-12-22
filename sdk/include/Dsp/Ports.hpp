// SPDX-License-Identifier: GPL-2.0-or-later
//
// Ports.h for C++, which has the ports themselves.

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Ports.h"

namespace dsp {

using EDmaControl = DspDmaControl;
constexpr EDmaControl kDC_ToData = DSP_TO_DATA;
constexpr EDmaControl kDC_FromData = DSP_FROM_DATA;
constexpr EDmaControl kDC_ToProgram = DSP_TO_PROGRAM;
constexpr EDmaControl kDC_FromProgram = DSP_FROM_PROGRAM;
constexpr EDmaControl kDC_Busy = DSP_BUSY;

constexpr uint16_t kMailWaiting = DSP_MAIL_WAITING;
constexpr uint16_t kMainMemoryMask = DSP_MAIN_MEMORY_MASK;

constexpr uint16_t kCoefficientCount = DSP_COEFFICIENT_COUNT;
constexpr uint16_t kSampleAddress = DSP_SAMPLE_ADDRESS;
constexpr uint16_t kCoefficientRom = DSP_COEFFICIENT_ROM;
constexpr uint16_t kCoefficientRomWords = DSP_COEFFICIENT_ROM_WORDS;
constexpr uint16_t kDataWords = DSP_DATA_WORDS;

} // namespace dsp
