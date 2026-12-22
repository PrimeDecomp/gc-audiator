// SPDX-License-Identifier: GPL-2.0-or-later
//
// Rom.h for C++.

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Rom.h"

#define DSP_OP [[gnu::always_inline]] inline

namespace dsp::rom {

[[noreturn]] DSP_OP void Reset() { DspRomReset(); }
DSP_OP void WaitForCpuMail() { DspRomWaitForCpuMail(); }
DSP_OP void WaitForDspMail() { DspRomWaitForDspMail(); }
[[noreturn]] DSP_OP void StartProgram() { DspRomStartProgram(); }
DSP_OP void LoadData() { DspRomLoadData(); }
DSP_OP void StoreData() { DspRomStoreData(); }
DSP_OP void Mix() { DspRomMix(); }
DSP_OP void MixTwo() { DspRomMixTwo(); }
DSP_OP void MixRamp() { DspRomMixRamp(); }
DSP_OP void MixTwoRamp() { DspRomMixTwoRamp(); }

} // namespace dsp::rom

#undef DSP_OP
