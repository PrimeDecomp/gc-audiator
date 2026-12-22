// SPDX-License-Identifier: GPL-2.0-or-later
//
// Object files: ELF, 32 bits, big-endian. Offsets, sizes and addresses count bytes as in any ELF
// file, two for each word of the DSP. No machine number is registered for this DSP.
//
// Sections, one for each function or variable:
//
//   .text.NAME    a function
//   .entry        the function that starts the program
//   .interrupt.N  the handler of an interrupt
//   .frame.NAME   the memory of a function's variables, without contents. Its sh_link is the
//                 function's section, and it has the symbol FUNCTION.frame. The return value comes
//                 first, with two words, if there is one, and then the parameters.
//   .data.NAME    a variable or constant with an initial value
//   .bss.NAME     a variable that starts as zero
//   .fixed.ADDR   words at a word address of the program
//
// Ports are absolute symbols. A relocation to a function is a call or jump to it. Jumps inside a
// function have relocations to its section instead.

#pragma once

#include <llvm/Support/Error.h>
#include <llvm/Support/MemoryBuffer.h>

#include <cstdint>
#include <string>
#include <vector>

namespace dsp {

enum class ERelocation : std::uint32_t {
  WordAddress = 1, // (symbol + addend) / 2
  ByteAddress = 2, // symbol + addend
};

struct SRelocation {
  std::uint32_t mPosition; // in words
  std::uint32_t mSymbol;
  std::int32_t mAddend; // in bytes
  ERelocation mType;
};

enum class ESection { Function, Table, Entry, Interrupt, Frame, Data, Zero, Fixed };

struct SSection {
  ESection mKind;
  std::string mName;                     // without the prefix
  std::uint16_t mNumber = 0;             // of the interrupt, or the address of fixed words
  std::uint32_t mSize = 0;               // in words
  std::uint32_t mFunction = 0;           // the section that a frame belongs to
  std::vector< std::uint16_t > mWords{}; // empty for frames and zeroed variables
  std::vector< SRelocation > mRelocations{};
  bool mIsKept = false; // even if nothing uses it

  // What the linker places in program memory, one after the other.
  bool IsCode() const { return mKind <= ESection::Interrupt; }
  bool HasWords() const { return mKind != ESection::Frame && mKind != ESection::Zero; }
};

enum class EBinding { Local, Global, Weak };
enum class ESymbol { Object, Function, Section };

struct SSymbol {
  static constexpr std::uint32_t kUndefined = 0xffffffff;
  static constexpr std::uint32_t kAbsolute = 0xfffffffe;

  std::string mName;
  ESymbol mType;
  EBinding mBinding = EBinding::Global;
  std::uint32_t mSection = kUndefined;
  std::uint32_t mAddress = 0; // in words, for absolute symbols. Others are where their section is
  std::uint32_t mSize = 0;    // in words
};

struct SObject {
  std::string mPath;
  std::vector< SSection > mSections{};
  std::vector< SSymbol > mSymbols{};
};

// Whether a file is ELF, or has a name that says it should be.
bool IsObject(const std::string& path);

llvm::Expected< SObject > ReadObject(const std::string& path);
// From memory. The name is only for messages.
llvm::Expected< SObject > ReadObject(llvm::MemoryBufferRef contents, const std::string& name);
llvm::Error WriteFile(const std::string& path, const std::string& contents);
llvm::Error WriteObject(const SObject& object, const std::string& path);

} // namespace dsp
