// SPDX-License-Identifier: GPL-2.0-or-later
//
// Interrupts.h for C++:
//
//   [[dsp::interrupt(dsp::kI_CpuMail)]] void OnMail() { ... }

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Interrupts.h"

#include <stdint.h>

namespace dsp {

using EInterrupt = DspInterrupt;
constexpr EInterrupt kI_StackOverflow = DSP_STACK_OVERFLOW;
constexpr EInterrupt kI_Interrupt2 = DSP_INTERRUPT_2;
constexpr EInterrupt kI_AcceleratorReadEnd = DSP_ACCELERATOR_READ_END;
constexpr EInterrupt kI_AcceleratorWriteEnd = DSP_ACCELERATOR_WRITE_END;
constexpr EInterrupt kI_AcceleratorSampleEnd = DSP_ACCELERATOR_SAMPLE_END;
constexpr EInterrupt kI_Interrupt6 = DSP_INTERRUPT_6;
constexpr EInterrupt kI_CpuMail = DSP_CPU_MAIL;

using EOpcode = DspOpcode;
constexpr EOpcode kOpcodeNop = DSP_OPCODE_NOP;
constexpr EOpcode kOpcodeHalt = DSP_OPCODE_HALT;
constexpr EOpcode kOpcodeJump = DSP_OPCODE_JUMP;
constexpr EOpcode kOpcodeReturnFromInterrupt = DSP_OPCODE_RETURN_FROM_INTERRUPT;
constexpr uint16_t kVectorCount = DSP_VECTOR_COUNT;

} // namespace dsp
