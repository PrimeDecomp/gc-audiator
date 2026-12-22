// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/CElfWriter.hpp"

#include <llvm/Support/MathExtras.h>

#include <algorithm>

namespace dsp {
namespace {

namespace ELF = llvm::ELF;

constexpr std::uint16_t kFileHeaderSize = 52;
constexpr std::uint16_t kSegmentHeaderSize = 32;
constexpr std::uint16_t kSectionHeaderSize = 40;
constexpr std::uint32_t kSymbolSize = 16;

template < typename... T >
void Append(std::string& out, T... values) {
  (AppendBytes(out, values), ...);
}

} // namespace

void AppendBytes(std::string& out, std::uint8_t value) { out += static_cast< char >(value); }

void AppendBytes(std::string& out, std::uint16_t value) {
  Append(out, static_cast< std::uint8_t >(value >> 8), static_cast< std::uint8_t >(value));
}

void AppendBytes(std::string& out, std::uint32_t value) {
  Append(out, static_cast< std::uint16_t >(value >> 16), static_cast< std::uint16_t >(value));
}

std::uint32_t CElfWriter::CStringTable::Add(const std::string& text) {
  const auto [found, isNew] = mPlaces.emplace(text, static_cast< std::uint32_t >(mContents.size()));
  if (isNew) {
    mContents += text;
    mContents += '\0';
  }

  return found->second;
}

CElfWriter::CElfWriter() : mContents(kFileHeaderSize, '\0') {
  mSections.push_back(
      {.mName = 0, .mHeader = {.mType = ELF::SHT_NULL, .mAlignment = 0}, .mOffset = 0, .mSize = 0});
}

std::uint32_t CElfWriter::AddSection(const std::string& name, const SHeader& header,
                                     const std::string& contents, std::uint32_t size) {
  mContents.resize(llvm::alignTo(mContents.size(), header.mAlignment));
  mSections.push_back(
      {.mName = mNames.Add(name),
       .mHeader = header,
       .mOffset = static_cast< std::uint32_t >(mContents.size()),
       .mSize = contents.empty() ? size : static_cast< std::uint32_t >(contents.size())});
  mContents += contents;
  return static_cast< std::uint32_t >(mSections.size() - 1);
}

std::uint32_t CElfWriter::AddSymbols(const std::vector< SSymbol >& symbols) {
  CStringTable names;
  std::string entries(kSymbolSize, '\0');
  for (const SSymbol& symbol : symbols) {
    Append(entries, names.Add(symbol.mName), symbol.mAddress, symbol.mSize, symbol.mInfo,
           std::uint8_t{0}, symbol.mSection);
  }

  const auto locals = std::ranges::count_if(
      symbols, [](const SSymbol& symbol) { return symbol.mInfo >> 4 == ELF::STB_LOCAL; });
  const std::uint32_t strings = AddSection(".strtab", {.mType = ELF::SHT_STRTAB}, names.Contents());
  return AddSection(".symtab",
                    {.mType = ELF::SHT_SYMTAB,
                     .mLink = strings,
                     .mInfo = static_cast< std::uint32_t >(locals + 1),
                     .mAlignment = 4,
                     .mEntrySize = kSymbolSize},
                    entries);
}

void CElfWriter::AddSegment(std::uint32_t section, std::uint32_t flags) {
  mSegments.emplace_back(section, flags);
}

std::string CElfWriter::Finish(std::uint16_t type, std::uint32_t entry) {
  mNames.Add(".shstrtab"); // before the table is written
  const std::uint32_t names =
      AddSection(".shstrtab", {.mType = ELF::SHT_STRTAB}, mNames.Contents());
  mContents.resize(llvm::alignTo(mContents.size(), 4));

  const auto segments = static_cast< std::uint32_t >(mContents.size());
  for (const auto& [section, flags] : mSegments) {
    const SPlaced& placed = mSections[section];
    const std::uint32_t inFile = placed.mHeader.mType == ELF::SHT_NOBITS ? 0 : placed.mSize;
    Append(mContents, std::uint32_t{ELF::PT_LOAD}, placed.mOffset, placed.mHeader.mAddress,
           placed.mHeader.mAddress, inFile, placed.mSize, flags, placed.mHeader.mAlignment);
  }

  const auto sections = static_cast< std::uint32_t >(mContents.size());
  for (const SPlaced& section : mSections) {
    const SHeader& header = section.mHeader;
    Append(mContents, section.mName, header.mType, header.mFlags, header.mAddress, section.mOffset,
           section.mSize, header.mLink, header.mInfo, header.mAlignment, header.mEntrySize);
  }

  std::string header;
  for (const int byte : {0x7f, 0x45, 0x4c, 0x46, 1 /* 32 bits */, 2 /* big-endian */, 1, 0, 0, 0, 0,
                         0, 0, 0, 0, 0}) {
    AppendBytes(header, static_cast< std::uint8_t >(byte));
  }

  Append(header, type, kElfMachine, std::uint32_t{1}, entry,
         mSegments.empty() ? std::uint32_t{0} : segments, sections, kElfVersion, kFileHeaderSize,
         kSegmentHeaderSize, static_cast< std::uint16_t >(mSegments.size()), kSectionHeaderSize,
         static_cast< std::uint16_t >(mSections.size()), static_cast< std::uint16_t >(names));
  mContents.replace(0, header.size(), header);
  return std::move(mContents);
}

} // namespace dsp
