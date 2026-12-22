// SPDX-License-Identifier: GPL-2.0-or-later
//
// Puts ELF files together: 32 bits, big-endian, for this DSP.

#pragma once

#include <llvm/BinaryFormat/ELF.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace dsp {

constexpr std::uint16_t kElfMachine = 0x4453; // "DS", as no number is registered
constexpr std::uint32_t kElfVersion = 1;      // of what Object.hpp describes, in the ELF flags

class CElfWriter {
public:
  struct SHeader { // the fields of a section header that sections do not set themselves
    std::uint32_t mType;
    std::uint32_t mFlags = 0;
    std::uint32_t mAddress = 0;
    std::uint32_t mLink = 0;
    std::uint32_t mInfo = 0;
    std::uint32_t mAlignment = 1;
    std::uint32_t mEntrySize = 0;
  };

  struct SSymbol {
    std::string mName;
    std::uint32_t mAddress;
    std::uint32_t mSize;
    std::uint8_t mInfo; // binding and type
    std::uint16_t mSection;
  };

  CElfWriter();
  // Returns the number of the section. The size is for those without contents.
  std::uint32_t AddSection(const std::string& name, const SHeader& header,
                           const std::string& contents, std::uint32_t size = 0);
  // Local symbols have to be the first ones. Returns the number of the section.
  std::uint32_t AddSymbols(const std::vector< SSymbol >& symbols);
  // Makes the section part of the program when it is loaded.
  void AddSegment(std::uint32_t section, std::uint32_t flags);
  std::string Finish(std::uint16_t type, std::uint32_t entry);

private:
  class CStringTable {
  public:
    std::uint32_t Add(const std::string& text);
    const std::string& Contents() const { return mContents; }

  private:
    std::string mContents{'\0'};
    std::map< std::string, std::uint32_t > mPlaces{{"", 0}};
  };

  struct SPlaced {
    std::uint32_t mName;
    SHeader mHeader;
    std::uint32_t mOffset;
    std::uint32_t mSize;
  };

  std::string mContents;
  CStringTable mNames;
  std::vector< SPlaced > mSections;
  std::vector< std::pair< std::uint32_t, std::uint32_t > > mSegments; // sections and flags
};

// Adds big-endian numbers to a string.
void AppendBytes(std::string& out, std::uint8_t value);
void AppendBytes(std::string& out, std::uint16_t value);
void AppendBytes(std::string& out, std::uint32_t value);

} // namespace dsp
