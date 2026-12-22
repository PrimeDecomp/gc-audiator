// SPDX-License-Identifier: GPL-2.0-or-later
//
// Where the SDK is: beside the installed program, or in the source and build folders if the program
// was only built.

#pragma once

#include <string>

namespace dsp::tools {

std::string FindSdkHeaders();
std::string FindSdkLibrary();
// Empty if this was installed without them.
std::string FindClangDirectory();

} // namespace dsp::tools
