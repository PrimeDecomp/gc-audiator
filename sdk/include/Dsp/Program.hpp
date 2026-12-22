// SPDX-License-Identifier: GPL-2.0-or-later
//
// Program.h for C++.

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Program.h"

namespace dsp {

using SProgram = DspProgram;
inline void ReceiveProgram(SProgram& program) { DspReceiveProgram(&program); }
[[noreturn]] inline void StartProgram(const SProgram& program) { DspStartProgram(&program); }

} // namespace dsp
