// SPDX-License-Identifier: GPL-2.0-or-later
//
// Keeps the C++ headers in step with those of C, which they are made of. Every header of C++
// includes this.

#pragma once

#include "Dsp/Version.h"

// The version of the C headers that those of C++ were last brought in line with.
#define DSP_CPP_BINDING_VERSION 1

#if DSP_CPP_BINDING_VERSION != DSP_SDK_VERSION
#error                                                                                             \
    "the C++ headers do not match the SDK: bring them in line with the C headers, then set the version"
#endif
