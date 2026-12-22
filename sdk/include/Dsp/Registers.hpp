// SPDX-License-Identifier: GPL-2.0-or-later
//
// Registers.h for C++, which has the registers themselves.

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Registers.h"

namespace dsp {

constexpr uint16_t kNoWrap = DSP_NO_WRAP;
constexpr uint16_t kHardwarePage = DSP_HARDWARE_PAGE;

// An accumulator's value when its middle part has just been loaded in 40-bit mode.
constexpr int32_t Middle(uint16_t value) { return DspMiddle(value); }

} // namespace dsp
