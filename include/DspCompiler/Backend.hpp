// SPDX-License-Identifier: GPL-2.0-or-later
//
// Turns LLVM IR into an object.

#pragma once

#include "DspCompiler/Object.hpp"

#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>

namespace dsp {

// Divisions in the module become calls of loops. Every value of a function has a fixed place in the
// function's frame. Whatever the DSP cannot do is an error, such as access to single bytes.
llvm::Expected< SObject > CompileToObject(llvm::Module& module);

} // namespace dsp
