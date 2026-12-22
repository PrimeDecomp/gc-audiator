// SPDX-License-Identifier: GPL-2.0-or-later
//
// Turns objects into a DSP program.

#pragma once

#include "DspCompiler/Object.hpp"
#include "DspCompiler/SProgram.hpp"

#include <llvm/Support/Error.h>

#include <vector>

namespace dsp {

// The program starts at 0x10 with the entry function. The SDK's library has one that sets up global
// variables, enables the interrupts that have handlers, runs main and halts. For that the linker
// has these symbols, whose addresses in bytes are the values:
//
//   __dsp_data_load   where the initial values of variables are, as a word address of the program
//   __dsp_data_words  how many there are. They go to the start of data memory
//   __dsp_zero_words  how many words after them start as zero
//   __dsp_interrupts  1 if interrupt 7 has a handler, plus 2 if another one has
//
// Every function's variables have a fixed place in data memory, and functions that can be active at
// the same time do not share any. Recursion is therefore an error. Handlers get copies of the
// functions that they share with other code. Whatever nothing uses is left out.
llvm::Expected< SProgram > Link(const std::vector< SObject >& objects);

} // namespace dsp
