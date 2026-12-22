/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The whole SDK, for C. Dsp/Dsp.hpp has it for C++, as inline functions over this:
 *
 *   DspSendMail(mail)                      dsp::SendMail(mail)
 *   DspClr(DSP_ACC0)                       dsp::op::Clr(op::ACC0)
 *   DspClr(DSP_ACC0, DspMv(...))           dsp::op::Clr(op::ACC0, op::Mv(...))
 *   DspIsZero()                            dsp::flags::Zero()
 *   DspRomReset()                          dsp::rom::Reset() */

#pragma once

#include "Dsp/Dma.h"
#include "Dsp/Instructions.h"
#include "Dsp/Interrupts.h"
#include "Dsp/Mail.h"
#include "Dsp/Names.h"
#include "Dsp/Operations.h"
#include "Dsp/Ports.h"
#include "Dsp/Program.h"
#include "Dsp/Registers.h"
#include "Dsp/Rom.h"
#include "Dsp/Version.h"
