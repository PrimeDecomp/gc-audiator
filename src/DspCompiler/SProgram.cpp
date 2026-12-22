// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/SProgram.hpp"

#include "DspCompiler/CElfWriter.hpp"

#include <llvm/ADT/StringExtras.h>
#include <llvm/ADT/Twine.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/Object/ELF.h>
#include <llvm/Support/Format.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/raw_ostream.h>

#include <set>

namespace dsp {
namespace {

// The same for every program, so headers of several programs can be included together.
constexpr const char* kMemoryMap = R"(#ifndef DSP_MEMORY_MAP
#define DSP_MEMORY_MAP
/* Program memory, in words. */
#define DSP_IRAM_ADDRESS 0x0000
#define DSP_IRAM_SIZE 0x1000
#define DSP_IROM_ADDRESS 0x8000
#define DSP_IROM_SIZE 0x1000
#define DSP_IROM_RESET 0x8000
#define DSP_IROM_START_PROGRAM 0x80b5
/* Data memory, in words. */
#define DSP_DRAM_ADDRESS 0x0000
#define DSP_DRAM_SIZE 0x1000
#define DSP_DROM_ADDRESS 0x1000
#define DSP_DROM_SIZE 0x0800
#define DSP_PORTS_ADDRESS 0xff00
#define DSP_PORTS_SIZE 0x0100
#endif
)";

constexpr const char* kVectors[] = {"RESET",
                                    "STACK_OVERFLOW",
                                    "INTERRUPT_2",
                                    "ACCELERATOR_READ_END",
                                    "ACCELERATOR_WRITE_END",
                                    "ACCELERATOR_SAMPLE_END",
                                    "INTERRUPT_6",
                                    "CPU_MAIL"};

// Makes a C name of one from the source: dsp::SendMail(unsigned long) becomes dsp_SendMail.
std::string Identifier(llvm::StringRef name) {
  name.consume_front("(anonymous namespace)::");
  std::string result;
  for (const char letter : name.take_until([](char c) { return c == '('; })) {
    if (llvm::isAlnum(letter)) {
      result += letter;
    } else if (!result.empty() && result.back() != '_') {
      result += '_';
    }
  }

  return result;
}

class CHeader {
public:
  explicit CHeader(const std::string& prefix) : mPrefix(prefix) {}

  void Comment(const llvm::Twine& text) { mOut << "\n/* " << text << " */\n"; }
  void Define(const std::string& name, std::uint32_t value) {
    // Overloads and copies for handlers have the same name.
    std::string unique = name;
    for (int i = 2; !mNames.insert(unique).second; ++i) {
      unique = name + "_" + std::to_string(i);
    }

    mOut << "#define " << mPrefix << '_' << unique << ' ' << llvm::format("0x%04x", value) << '\n';
  }

  void Define(const std::string& kind, const std::vector< SLocation >& locations) {
    for (const SLocation& location : locations) {
      Define(kind + "_" + Identifier(location.mName), location.mAddress);
    }
  }

  std::string mText;
  llvm::raw_string_ostream mOut{mText};

private:
  std::string mPrefix;
  std::set< std::string > mNames;
};

} // namespace

std::string MakeHeader(const SProgram& program, const std::string& prefix) {
  CHeader header(prefix);
  header.mOut
      << "/* Written by gc-audiator. Addresses are in words, and sizes in bytes where they say "
         "so. */\n\n#ifndef "
      << prefix << "_LOCATIONS\n#define " << prefix << "_LOCATIONS\n\n"
      << kMemoryMap;
  header.Comment("The program, which has to be loaded at PROGRAM and started at ENTRY.");
  header.Define("PROGRAM", 0);
  header.Define("PROGRAM_BYTES", static_cast< std::uint32_t >(program.mWords.size() * 2));
  header.Define("ENTRY", program.mEntry);
  header.Comment("Vectors, and the functions that handle interrupts.");
  for (std::uint32_t i = 0; const char* name : kVectors) {
    header.Define(std::string("VECTOR_") + name, i++ * 2);
  }

  for (const auto& [number, handler] : program.mHandlers) {
    header.Define(std::string("HANDLER_") + kVectors[number], handler.mAddress);
  }

  header.Comment("Data memory from here on is not used by the program's own variables.");
  header.Define("FREE_DATA", program.mDataWords);
  const auto section = [&](const char* comment, const char* kind,
                           const std::vector< SLocation >& locations) {
    if (!locations.empty()) {
      header.Comment(comment);
      header.Define(kind, locations);
    }
  };

  section("Functions.", "FUNCTION", program.mFunctions);
  section("Constants in program memory.", "CODE", program.mConstants);
  section("Variables in data memory.", "VARIABLE", program.mVariables);
  section("Ports, and shared data memory.", "PORT", program.mPorts);
  header.mOut << "\n#endif\n";
  return std::move(header.mText);
}

std::string MakeMap(const SProgram& program) {
  std::string text;
  llvm::raw_string_ostream out(text);
  out << "Addresses and sizes are in words.\n";
  const auto table = [&](const char* title, const std::vector< SLocation >& locations) {
    if (!locations.empty()) {
      out << '\n' << title << "\n\n  Address  Size  Name\n";
    }

    for (const SLocation& location : locations) {
      out << llvm::format("  %04x     %04x  ", location.mAddress, location.mSize) << location.mName
          << "  (" << location.mObject << ")\n";
    }
  };

  // Handlers are in the table of functions too, but here they have their interrupts.
  std::vector< SLocation > handlers;
  for (const auto& [number, handler] : program.mHandlers) {
    handlers.push_back(handler);
    handlers.back().mName = "interrupt " + std::to_string(number) + ": " + handler.mName;
  }

  out << llvm::format("Entry %04x, %04x words of program, %04x words of data\n", program.mEntry,
                      static_cast< unsigned >(program.mWords.size()), program.mDataWords);
  table("Interrupt handlers", handlers);
  table("Functions", program.mFunctions);
  table("Constants in program memory", program.mConstants);
  table("Variables in data memory", program.mVariables);
  table("Variables of functions, which share memory unless they can be active together",
        program.mFrames);
  table("Ports, and shared data memory", program.mPorts);
  return text;
}

namespace ELF = llvm::ELF;

std::string MakeBinary(const SProgram& program) {
  std::string words;
  for (const std::uint16_t word : program.mWords) {
    AppendBytes(words, word);
  }

  return words;
}

std::string MakeElf(const SProgram& program) {
  CElfWriter elf;

  // The program has its contents, and data memory only a size: the program fills it itself.
  const std::uint32_t text = elf.AddSection(
      ".text",
      {.mType = ELF::SHT_PROGBITS, .mFlags = ELF::SHF_ALLOC | ELF::SHF_EXECINSTR, .mAlignment = 2},
      MakeBinary(program));
  const std::uint32_t data = elf.AddSection(".data",
                                            {.mType = ELF::SHT_NOBITS,
                                             .mFlags = ELF::SHF_ALLOC | ELF::SHF_WRITE,
                                             .mAddress = kElfData,
                                             .mAlignment = 2},
                                            "", program.mDataWords * 2);
  elf.AddSegment(text, ELF::PF_R | ELF::PF_X);
  if (program.mDataWords != 0) {
    elf.AddSegment(data, ELF::PF_R | ELF::PF_W);
  }

  // All symbols are local, because copies for handlers have the same names.
  std::vector< CElfWriter::SSymbol > symbols;
  const auto add = [&](const std::vector< SLocation >& locations, std::uint32_t base,
                       std::uint8_t type, std::uint32_t section) {
    for (const SLocation& location : locations) {
      symbols.push_back({location.mSymbol, base + location.mAddress * 2, location.mSize * 2, type,
                         static_cast< std::uint16_t >(section)});
    }
  };

  // In program memory.
  add(program.mFunctions, 0, ELF::STT_FUNC, text);
  add(program.mConstants, 0, ELF::STT_OBJECT, text);

  // In data memory. Ports are outside of the part that the program's variables take.
  add(program.mVariables, kElfData, ELF::STT_OBJECT, data);
  add(program.mFrames, kElfData, ELF::STT_OBJECT, data);
  add(program.mPorts, kElfData, ELF::STT_OBJECT, ELF::SHN_ABS);
  elf.AddSymbols(symbols);

  return elf.Finish(ELF::ET_EXEC, program.mEntry * 2u);
}

namespace {

using ElfType = llvm::object::ELF32BE;
using ElfFile = llvm::object::ELFFile< ElfType >;

llvm::Error ReadWords(const ElfFile& file, const ElfType::Shdr& section, SProgram& program) {
  auto bytes = file.getSectionContents(section);
  if (!bytes) {
    return bytes.takeError();
  }

  for (std::size_t i = 0; i + 1 < bytes->size(); i += 2) {
    program.mWords.push_back(static_cast< std::uint16_t >((*bytes)[i] << 8 | (*bytes)[i + 1]));
  }

  return llvm::Error::success();
}

llvm::Error ReadFunctions(const ElfFile& file, const ElfType::Shdr& table, const std::string& path,
                          SProgram& program) {
  auto symbols = file.symbols(&table);
  if (!symbols) {
    return symbols.takeError();
  }

  auto names = file.getStringTableForSymtab(table);
  if (!names) {
    return names.takeError();
  }

  for (const ElfType::Sym& symbol : *symbols) {
    if (symbol.getType() != ELF::STT_FUNC) {
      continue;
    }

    auto name = symbol.getName(*names);
    if (!name) {
      return name.takeError();
    }

    program.mFunctions.push_back(
        {llvm::demangle(name->str()), symbol.st_value / 2, symbol.st_size / 2, path, name->str()});
  }

  return llvm::Error::success();
}

} // namespace

llvm::Expected< SProgram > ReadElf(const std::string& path) {
  const auto fail = [&](llvm::Error error) {
    return llvm::createStringError(path + ": " + llvm::toString(std::move(error)));
  };

  const auto buffer = llvm::MemoryBuffer::getFile(path);
  if (!buffer) {
    return llvm::createStringError(path + ": " + buffer.getError().message());
  }

  const llvm::StringRef contents = (*buffer)->getBuffer();
  auto file = ElfFile::create(contents);
  if (!file) {
    return fail(file.takeError());
  }

  // LLVM does not check the class and byte order against the type that it is asked for.
  if (!contents.starts_with("\177ELF\1\2") || file->getHeader().e_machine != kElfMachine ||
      file->getHeader().e_type != ELF::ET_EXEC) {
    return llvm::createStringError(path + ": is not a linked program for the DSP");
  }

  auto sections = file->sections();
  if (!sections) {
    return fail(sections.takeError());
  }

  SProgram program;
  program.mEntry = static_cast< std::uint16_t >(file->getHeader().e_entry / 2);
  for (const ElfType::Shdr& section : *sections) {
    llvm::Error error = llvm::Error::success();
    if (section.sh_type == ELF::SHT_PROGBITS) {
      error = ReadWords(*file, section, program);
    } else if (section.sh_type == ELF::SHT_SYMTAB) {
      error = ReadFunctions(*file, section, path, program);
    }

    if (error) {
      return fail(std::move(error));
    }
  }

  return program;
}

} // namespace dsp
