// SPDX-License-Identifier: GPL-2.0-or-later
//
// A linked program, and where everything in it is.

#pragma once

#include <llvm/Support/Error.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace dsp {

// Addresses and sizes are in words.
struct SLocation {
  std::string mName; // as in the source
  std::uint32_t mAddress;
  std::uint32_t mSize;
  std::string mObject; // the path of the file it comes from
  std::string mSymbol; // the name in objects
};

struct SProgram {
  std::vector< std::uint16_t > mWords;
  std::uint16_t mEntry = 0;
  std::map< std::uint16_t, SLocation > mHandlers; // by interrupt
  std::vector< SLocation > mFunctions;
  std::vector< SLocation > mConstants; // at fixed addresses
  std::vector< SLocation > mVariables;
  std::vector< SLocation > mPorts;
  std::vector< SLocation > mFrames; // variables of functions
  std::uint32_t mInitializedWords = 0;
  std::uint32_t mDataWords = 0; // from address 0, with the variables of functions
};

// A header for C, C++ and assembly with all of this as macros. The prefix is for their names.
std::string MakeHeader(const SProgram& program, const std::string& prefix);

// A table for people, in the order of addresses.
std::string MakeMap(const SProgram& program);

// The program as an ELF file with its symbols, for debuggers and other tools. Addresses are in
// bytes. The program is at 0 and data memory at kElfData, because both start at 0 on the DSP.
constexpr std::uint32_t kElfData = 0x800000;
std::string MakeElf(const SProgram& program);
// Only the words, entry and functions.
llvm::Expected< SProgram > ReadElf(const std::string& path);

// The words as bytes, which is what the CPU loads.
std::string MakeBinary(const SProgram& program);

} // namespace dsp
