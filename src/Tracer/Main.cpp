// SPDX-License-Identifier: GPL-2.0-or-later
//
// gc-dsptrace: runs a program in Dolphin's DSP interpreter and prints what every instruction does.
// It stands in for the CPU too: it sends the mails given to it, and shows those that the DSP sends.

#include "CDspMachine.hpp"
#include "DspAssembler/Disassembler.hpp"
#include "DspCompiler/Object.hpp"
#include "DspCompiler/SProgram.hpp"

#include "Core/DSP/DSPCore.h"

#include <llvm/ADT/StringExtras.h>
#include <llvm/BinaryFormat/Magic.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Format.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/raw_ostream.h>

#include <map>

namespace {

namespace cl = llvm::cl;

cl::opt< std::string > sProgram(cl::Positional, cl::Required,
                                cl::desc("<program.elf, or a raw binary>"));
cl::opt< std::string > sRom("rom", cl::value_desc("file"),
                            cl::desc("The DSP's ROM, for programs that call it. Dolphin has a free "
                                     "one in Data/Sys/GC/dsp_rom.bin"));
cl::opt< std::string > sCoefficients("coefficients", cl::value_desc("file"),
                                     cl::desc("The ROM in data memory, dsp_coef.bin in Dolphin"));
cl::opt< std::string > sMemory("memory", cl::value_desc("file"),
                               cl::desc("What main memory starts with (default: zeros)"));
cl::opt< std::string > sSaveMemory("save-memory", cl::value_desc("file"),
                                   cl::desc("Write the 1 MiB of main memory at the end"));
cl::list< std::string > sMails("mail", cl::CommaSeparated, cl::value_desc("hex,..."),
                               cl::desc("Mails from the CPU, sent as soon as there is room"));
cl::opt< std::string > sFunction("function", cl::value_desc("name"),
                                 cl::desc("Only print this function (needs an ELF file)"));
cl::opt< bool > sShowRom("show-rom", cl::desc("Print instructions in the ROM too"));
cl::opt< bool > sQuiet("quiet", cl::desc("Only print mails and the end"));
cl::opt< std::uint64_t > sLimit("limit", cl::init(1'000'000),
                                cl::desc("Instructions to run at most (default: 1000000)"));

[[noreturn]] void Stop(const llvm::Twine& message) {
  llvm::errs() << "error: " << message << '\n';
  std::exit(1);
}

std::string ReadFile(const std::string& path) {
  const auto file = llvm::MemoryBuffer::getFile(path);
  if (!file) {
    Stop(path + ": " + file.getError().message());
  }

  return (*file)->getBuffer().str();
}

std::vector< std::uint16_t > ToWords(const std::string& bytes) {
  std::vector< std::uint16_t > words;
  for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
    words.push_back(static_cast< std::uint16_t >(static_cast< std::uint8_t >(bytes[i]) << 8 |
                                                 static_cast< std::uint8_t >(bytes[i + 1])));
  }

  return words;
}

std::vector< std::uint16_t > ReadWords(const std::string& path) {
  return path.empty() ? std::vector< std::uint16_t >() : ToWords(ReadFile(path));
}

using Registers = std::vector< std::pair< std::string, std::uint64_t > >;

Registers ReadRegisters(const DSP::DSP_Regs& r) {
  Registers result;
  for (int i = 0; i < 4; ++i) {
    result.emplace_back("AR" + std::to_string(i), r.ar[i]);
    result.emplace_back("IX" + std::to_string(i), r.ix[i]);
    result.emplace_back("WR" + std::to_string(i), r.wr[i]);
  }

  for (int i = 0; i < 2; ++i) {
    result.emplace_back("AX" + std::to_string(i), r.ax[i].val);
    result.emplace_back("ACC" + std::to_string(i), r.ac[i].val & 0xffffffffff);
  }

  // The product is the sum of its parts.
  result.emplace_back("PROD", ((static_cast< std::uint64_t >(r.prod.h) << 32) +
                               (static_cast< std::uint64_t >(r.prod.m) << 16) +
                               (static_cast< std::uint64_t >(r.prod.m2) << 16) + r.prod.l) &
                                  0xffffffffff);
  result.emplace_back("CR", r.cr);
  result.emplace_back("SR", r.sr);
  return result;
}

class CTracer {
public:
  CTracer(dsp::SProgram program, CDspMachine& machine)
  : mProgram(std::move(program)), mMachine(machine) {}

  void Run();

private:
  const dsp::SLocation* FindFunction(std::uint16_t address) const;
  std::string Instruction(std::uint16_t address);
  bool IsShown(std::uint16_t address) const;
  void PrintStep(std::uint16_t address, const Registers& before,
                 const std::vector< std::uint16_t >& memory);
  void ExchangeMail();

  dsp::SProgram mProgram;
  CDspMachine& mMachine;
  std::size_t mNextMail = 0;
};

const dsp::SLocation* CTracer::FindFunction(std::uint16_t address) const {
  for (const dsp::SLocation& function : mProgram.mFunctions) {
    if (address >= function.mAddress && address < function.mAddress + function.mSize) {
      return &function;
    }
  }

  return nullptr;
}

std::string CTracer::Instruction(std::uint16_t address) {
  const DSP::SDSP& state = mMachine.State();
  const std::uint16_t* memory = address >= 0x8000 ? state.irom : state.iram;
  const std::uint16_t words[] = {memory[address & 0xfff], memory[(address + 1) & 0xfff]};
  const auto in = dsp::Decode(words, 0);
  dsp::SDisassemblyOptions options;
  options.mUseLabels = false;
  const std::string text = dsp::Disassemble(std::span(words).first(in.Size()), options);
  std::string line;
  for (const llvm::StringRef part : llvm::split(text, '\n')) {
    if (!part.trim().empty()) {
      line += part.trim();
    }
  }

  // One space after the name is enough.
  const auto [name, operands] = llvm::StringRef(line).split(' ');
  return operands.empty() ? name.str() : (name + " " + operands.ltrim()).str();
}

bool CTracer::IsShown(std::uint16_t address) const {
  if (sQuiet) {
    return false;
  }

  if (!sFunction.empty()) {
    const dsp::SLocation* function = FindFunction(address);
    return function && (function->mName == sFunction || function->mSymbol == sFunction);
  }

  return address < 0x8000 || sShowRom;
}

void CTracer::PrintStep(std::uint16_t address, const Registers& before,
                        const std::vector< std::uint16_t >& memory) {
  const DSP::SDSP& state = mMachine.State();
  std::string place;
  if (const dsp::SLocation* function = FindFunction(address)) {
    const llvm::StringRef name = llvm::StringRef(function->mName).split('(').first;
    place = (name + "+" + llvm::utohexstr(address - function->mAddress, true)).str();
  }

  std::string changes;
  llvm::raw_string_ostream out(changes);
  const Registers after = ReadRegisters(state.r);
  for (std::size_t i = 0; i < after.size(); ++i) {
    if (after[i].second != before[i].second) {
      const bool isWide = after[i].first.starts_with("ACC") || after[i].first == "PROD";
      const unsigned digits = isWide ? 10 : after[i].first.starts_with("AX") ? 8 : 4;
      out << ' ' << after[i].first << '=' << llvm::format_hex_no_prefix(after[i].second, digits);
    }
  }

  for (std::size_t i = 0; i < memory.size(); ++i) {
    if (state.dram[i] != memory[i]) {
      out << llvm::format(" [%04x]=%04x", static_cast< unsigned >(i), state.dram[i]);
    }
  }

  llvm::outs() << llvm::format("%04x  %-24s  %-40s", address, place.c_str(),
                               Instruction(address).c_str())
               << changes << '\n';
}

void CTracer::ExchangeMail() {
  DSP::SDSP& state = mMachine.State();
  if (state.PeekMailbox(DSP::Mailbox::DSP) & 0x80000000) {
    // Reading the low half is what makes room again.
    const std::uint32_t mail = state.PeekMailbox(DSP::Mailbox::DSP);
    state.ReadMailboxLow(DSP::Mailbox::DSP);
    llvm::outs() << llvm::format("      mail from the DSP: %08x\n", mail);
  }

  if (mNextMail < sMails.size() && !(state.PeekMailbox(DSP::Mailbox::CPU) & 0x80000000)) {
    std::uint32_t mail = 0;
    if (llvm::StringRef(sMails[mNextMail]).getAsInteger(16, mail)) {
      Stop("not a hexadecimal number: " + sMails[mNextMail]);
    }

    state.WriteMailboxHigh(DSP::Mailbox::CPU, static_cast< std::uint16_t >(mail >> 16));
    state.WriteMailboxLow(DSP::Mailbox::CPU, static_cast< std::uint16_t >(mail));
    llvm::outs() << llvm::format("      mail from the CPU: %08x\n", mail);
    ++mNextMail;
  }
}

void CTracer::Run() {
  DSP::SDSP& state = mMachine.State();
  mMachine.Load(mProgram.mWords);
  mMachine.Analyze();
  state.pc = mProgram.mEntry;
  std::uint64_t steps = 0;
  const char* reason = "limit reached";
  for (; steps < sLimit; ++steps) {
    if (mMachine.IsHalted()) {
      reason = "halted";
      break;
    }

    if (state.pc >= 0x8000 && sRom.empty()) {
      reason = "went to the ROM, which needs -rom";
      break;
    }

    // TIMING: mails arrive between any two instructions, much faster than a CPU could send them.
    ExchangeMail();
    const std::uint16_t address = state.pc;
    if (IsShown(address)) {
      const Registers before = ReadRegisters(state.r);
      const std::vector< std::uint16_t > memory(state.dram, state.dram + 0x1000);
      mMachine.Step();
      PrintStep(address, before, memory);
    } else {
      mMachine.Step();
    }
  }

  ExchangeMail();
  llvm::outs() << llvm::format("%s at %04x after %llu instructions\n", reason, state.pc,
                               static_cast< unsigned long long >(steps));
}

} // namespace

int main(int argc, char** argv) {
  cl::ParseCommandLineOptions(argc, argv,
                              "Runs a DSP program in Dolphin's interpreter, step by step\n");
  dsp::SProgram program;
  const std::string contents = ReadFile(sProgram);
  if (llvm::identify_magic(contents) == llvm::file_magic::unknown) {
    program.mWords = ToWords(contents);
    program.mEntry = 0x10;
  } else {
    auto elf = dsp::ReadElf(sProgram);
    if (!elf) {
      Stop(llvm::toString(elf.takeError()));
    }

    program = std::move(*elf);
  }

  if (program.mWords.size() > CDspMachine::kProgramWords) {
    Stop("the program does not fit in program memory");
  }

  CDspMachine machine(ReadWords(sRom), ReadWords(sCoefficients));
  if (!sMemory.empty()) {
    const std::string memory = ReadFile(sMemory);
    std::copy_n(memory.begin(), std::min(memory.size(), machine.mMainMemory.size()),
                machine.mMainMemory.begin());
  }

  CTracer(std::move(program), machine).Run();
  if (!sSaveMemory.empty()) {
    const std::string memory(machine.mMainMemory.begin(), machine.mMainMemory.end());
    if (llvm::Error error = dsp::WriteFile(sSaveMemory, memory)) {
      Stop(llvm::toString(std::move(error)));
    }
  }

  return 0;
}
