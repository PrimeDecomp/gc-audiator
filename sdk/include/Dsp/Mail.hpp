// SPDX-License-Identifier: GPL-2.0-or-later
//
// Mail.h for C++.

#pragma once

#include "Dsp/Mail.h"
#include "Dsp/Ports.hpp"

namespace dsp {

inline bool HasMail() { return DspHasMail(); }
inline uint32_t ReceiveMail() { return DspReceiveMail(); }
inline void SendMail(uint32_t mail) { DspSendMail(mail); }
inline void InterruptCpu() { DspInterruptCpu(); }

} // namespace dsp
