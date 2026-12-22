// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/Object.hpp"

#include "DspCompiler/CElfWriter.hpp"

#include <llvm/ADT/StringExtras.h>
#include <llvm/BinaryFormat/ELF.h>
#include <llvm/BinaryFormat/Magic.h>
#include <llvm/Object/ELF.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>

#include <optional>

namespace dsp {
namespace {

namespace ELF = llvm::ELF;
using ElfType = llvm::object::ELF32BE;

struct SKind {
  ESection mKind;
  llvm::StringLiteral mPrefix;
  std::uint32_t mType;
  std::uint32_t mFlags;
};

constexpr std::uint32_t kCode = ELF::SHF_ALLOC | ELF::SHF_EXECINSTR;
constexpr std::uint32_t kData = ELF::SHF_ALLOC | ELF::SHF_WRITE;
constexpr SKind kKinds[] = {
    {ESection::Function, ".text.", ELF::SHT_PROGBITS, kCode},
    {ESection::Table, ".table.", ELF::SHT_PROGBITS, kCode},
    {ESection::Entry, ".entry", ELF::SHT_PROGBITS, kCode},
    {ESection::Interrupt, ".interrupt.", ELF::SHT_PROGBITS, kCode},
    {ESection::Frame, ".frame.", ELF::SHT_NOBITS, kData | ELF::SHF_LINK_ORDER},
    {ESection::Data, ".data.", ELF::SHT_PROGBITS, kData},
    {ESection::Zero, ".bss.", ELF::SHT_NOBITS, kData},
    {ESection::Fixed, ".fixed.", ELF::SHT_PROGBITS, kCode},
};

const SKind& KindOf(const SSection& section) {
  return kKinds[static_cast< std::size_t >(section.mKind)];
}

std::string NameOf(const SSection& section) {
  const std::string prefix = KindOf(section).mPrefix.str();
  switch (section.mKind) {
  case ESection::Entry:
    return prefix;
  case ESection::Interrupt:
    return prefix + std::to_string(section.mNumber);
  case ESection::Fixed:
    return prefix + llvm::utohexstr(section.mNumber);
  default:
    return prefix + section.mName;
  }
}

llvm::Error Error(const llvm::Twine& message) { return llvm::createStringError(message); }

} // namespace

bool IsObject(const std::string& path) {
  llvm::file_magic magic;
  return llvm::sys::path::extension(path) == ".o" ||
         (!llvm::identify_magic(path, magic) && magic == llvm::file_magic::elf_relocatable);
}

llvm::Error WriteObject(const SObject& object, const std::string& path) {
  CElfWriter elf;
  // The sections of the object come first, so their numbers only move by one.
  for (const SSection& section : object.mSections) {
    std::string bytes;
    for (const std::uint16_t word : section.mWords) {
      AppendBytes(bytes, word);
    }

    elf.AddSection(NameOf(section),
                   {.mType = KindOf(section).mType,
                    .mFlags = KindOf(section).mFlags | (section.mIsKept ? ELF::SHF_GNU_RETAIN : 0u),
                    .mLink = section.mKind == ESection::Frame ? section.mFunction + 1 : 0,
                    .mAlignment = 2},
                   bytes, section.mSize * 2);
  }

  std::vector< CElfWriter::SSymbol > symbols;
  std::vector< std::uint32_t > places(object.mSymbols.size());
  for (const bool isLocal : {true, false}) {
    for (std::size_t i = 0; i < object.mSymbols.size(); ++i) {
      const SSymbol& symbol = object.mSymbols[i];
      if ((symbol.mBinding == EBinding::Local) != isLocal) {
        continue;
      }

      const std::uint8_t binding = isLocal                             ? ELF::STB_LOCAL
                                   : symbol.mBinding == EBinding::Weak ? ELF::STB_WEAK
                                                                       : ELF::STB_GLOBAL;
      const std::uint8_t type = symbol.mType == ESymbol::Section    ? ELF::STT_SECTION
                                : symbol.mType == ESymbol::Function ? ELF::STT_FUNC
                                                                    : ELF::STT_OBJECT;
      const auto section = static_cast< std::uint16_t >(
          symbol.mSection == SSymbol::kUndefined  ? std::uint32_t{ELF::SHN_UNDEF}
          : symbol.mSection == SSymbol::kAbsolute ? std::uint32_t{ELF::SHN_ABS}
                                                  : symbol.mSection + 1);
      symbols.push_back({symbol.mName, symbol.mAddress * 2, symbol.mSize * 2,
                         static_cast< std::uint8_t >(binding << 4 | type), section});
      places[i] = static_cast< std::uint32_t >(symbols.size());
    }
  }

  const std::uint32_t table = elf.AddSymbols(symbols);
  std::uint32_t last = table;
  for (std::size_t i = 0; i < object.mSections.size(); ++i) {
    if (object.mSections[i].mRelocations.empty()) {
      continue;
    }

    std::string relocations;
    for (const SRelocation& relocation : object.mSections[i].mRelocations) {
      AppendBytes(relocations, relocation.mPosition * 2);
      AppendBytes(relocations,
                  places[relocation.mSymbol] << 8 | static_cast< std::uint32_t >(relocation.mType));
      AppendBytes(relocations, static_cast< std::uint32_t >(relocation.mAddend));
    }

    last = elf.AddSection(".rela" + NameOf(object.mSections[i]),
                          {.mType = ELF::SHT_RELA,
                           .mFlags = ELF::SHF_INFO_LINK,
                           .mLink = table,
                           .mInfo = static_cast< std::uint32_t >(i + 1),
                           .mAlignment = 4,
                           .mEntrySize = sizeof(ElfType::Rela)},
                          relocations);
  }

  if (last + 1 >= ELF::SHN_LORESERVE) {
    return Error(path + ": too many sections");
  }

  return WriteFile(path, elf.Finish(ELF::ET_REL, 0));
}

llvm::Error WriteFile(const std::string& path, const std::string& contents) {
  std::error_code error;
  llvm::raw_fd_ostream file(path, error);
  if (!error) {
    file << contents;
    file.close();
    error = file.error();
    file.clear_error();
  }

  return error ? Error("cannot write " + path + ": " + error.message()) : llvm::Error::success();
}

namespace {

std::optional< SSection > ReadSection(llvm::StringRef name, const ElfType::Shdr& header) {
  const std::uint32_t flags = header.sh_flags & ~static_cast< std::uint32_t >(ELF::SHF_GNU_RETAIN);
  for (const SKind& kind : kKinds) {
    if (header.sh_type == kind.mType && flags == kind.mFlags && name.consume_front(kind.mPrefix)) {
      SSection section{.mKind = kind.mKind, .mName = name.str()};
      const bool isNumbered = kind.mKind == ESection::Interrupt || kind.mKind == ESection::Fixed;
      if (isNumbered &&
          name.getAsInteger(kind.mKind == ESection::Fixed ? 16 : 10, section.mNumber)) {
        return std::nullopt;
      }

      section.mSize = header.sh_size / 2;
      section.mIsKept = flags != header.sh_flags;
      return section;
    }
  }

  return std::nullopt;
}

llvm::Expected< SObject > ParseObject(llvm::StringRef contents, const std::string& path) {
  auto file = llvm::object::ELFFile< ElfType >::create(contents);
  if (!file) {
    return file.takeError();
  }

  if (contents.size() < sizeof(ElfType::Ehdr) ||
      !contents.starts_with(llvm::StringRef("\177ELF\1\2")) ||
      file->getHeader().e_machine != kElfMachine || file->getHeader().e_type != ELF::ET_REL) {
    return Error("is not an object for the DSP");
  }

  if (file->getHeader().e_flags != kElfVersion) {
    return Error("comes from another version of the compiler");
  }

  auto headers = file->sections();
  if (!headers) {
    return headers.takeError();
  }

  SObject object{.mPath = path};
  constexpr std::uint32_t kNone = 0xffffffff;
  std::vector< std::uint32_t > places(headers->size(), kNone);
  const auto place = [&](std::uint32_t index) {
    return index < places.size() ? places[index] : kNone;
  };

  const ElfType::Shdr* table = nullptr;
  for (std::size_t i = 0; i < headers->size(); ++i) {
    const ElfType::Shdr& header = (*headers)[i];
    if (header.sh_type == ELF::SHT_SYMTAB) {
      table = &header;
    }

    auto name = file->getSectionName(header);
    if (!name) {
      return name.takeError();
    }

    auto section = ReadSection(*name, header);
    if (!section) {
      if (header.sh_flags & ELF::SHF_ALLOC) {
        return Error("has an unknown section " + *name);
      }

      continue;
    }

    if (section->HasWords()) {
      auto bytes = file->getSectionContents(header);
      if (!bytes) {
        return bytes.takeError();
      }

      for (std::size_t j = 0; j + 1 < bytes->size(); j += 2) {
        section->mWords.push_back(static_cast< std::uint16_t >((*bytes)[j] << 8 | (*bytes)[j + 1]));
      }
    }

    section->mFunction = header.sh_link;
    places[i] = static_cast< std::uint32_t >(object.mSections.size());
    object.mSections.push_back(std::move(*section));
  }

  for (SSection& section : object.mSections) {
    if (section.mKind == ESection::Frame) {
      section.mFunction = place(section.mFunction);
      if (section.mFunction == kNone || !object.mSections[section.mFunction].IsCode()) {
        return Error("has a frame without a function");
      }
    }
  }

  auto symbols = file->symbols(table);
  if (!symbols) {
    return symbols.takeError();
  }

  if (table) {
    auto names = file->getStringTableForSymtab(*table);
    if (!names) {
      return names.takeError();
    }

    for (const ElfType::Sym& entry : *symbols) {
      auto name = entry.getName(*names);
      if (!name) {
        return name.takeError();
      }

      SSymbol symbol{.mName = name->str(),
                     .mType = entry.getType() == ELF::STT_SECTION ? ESymbol::Section
                              : entry.getType() == ELF::STT_FUNC  ? ESymbol::Function
                                                                  : ESymbol::Object};
      symbol.mBinding = entry.getBinding() == ELF::STB_LOCAL  ? EBinding::Local
                        : entry.getBinding() == ELF::STB_WEAK ? EBinding::Weak
                                                              : EBinding::Global;
      symbol.mAddress = entry.st_value / 2;
      symbol.mSize = entry.st_size / 2;
      if (entry.st_shndx == ELF::SHN_ABS) {
        symbol.mSection = SSymbol::kAbsolute;
      } else if (entry.st_shndx != ELF::SHN_UNDEF) {
        symbol.mSection = place(entry.st_shndx);
        if (symbol.mSection == kNone || symbol.mAddress != 0) {
          return Error("has a symbol that is not at a section: " + symbol.mName);
        }
      }

      object.mSymbols.push_back(std::move(symbol));
    }
  }

  for (const ElfType::Shdr& header : *headers) {
    if (header.sh_type != ELF::SHT_RELA) {
      continue;
    }

    auto relocations = file->relas(header);
    if (!relocations) {
      return relocations.takeError();
    }

    const std::uint32_t target = place(header.sh_info);
    if (target == kNone) {
      return Error("has relocations for an unknown section");
    }

    SSection& section = object.mSections[target];
    for (const ElfType::Rela& entry : *relocations) {
      const auto type = static_cast< ERelocation >(entry.getType(false));
      if (entry.r_offset / 2 >= section.mWords.size() ||
          entry.getSymbol(false) >= object.mSymbols.size() ||
          (type != ERelocation::WordAddress && type != ERelocation::ByteAddress)) {
        return Error("has a bad relocation");
      }

      section.mRelocations.push_back(
          {entry.r_offset / 2, entry.getSymbol(false), entry.r_addend, type});
    }
  }

  return object;
}

} // namespace

llvm::Expected< SObject > ReadObject(const std::string& path) {
  const auto file = llvm::MemoryBuffer::getFile(path);
  if (!file) {
    return Error(path + ": " + file.getError().message());
  }

  return ReadObject((*file)->getMemBufferRef(), path);
}

llvm::Expected< SObject > ReadObject(llvm::MemoryBufferRef contents, const std::string& name) {
  // Members of archives are only aligned to 2 bytes, and LLVM's structures need 4.
  const auto copy = llvm::MemoryBuffer::getMemBufferCopy(contents.getBuffer());
  auto object = ParseObject(copy->getBuffer(), name);
  if (!object) {
    return Error(name + ": " + llvm::toString(object.takeError()));
  }

  return object;
}

} // namespace dsp
