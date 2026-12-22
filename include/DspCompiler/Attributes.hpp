// SPDX-License-Identifier: GPL-2.0-or-later
//
// The attributes that this compiler adds to C and C++:
//
//   [[dsp::interrupt(7)]] void OnMail() { ... }
//   [[dsp::port(0xfffe)]] extern volatile uint16_t gCpuMailHigh;
//   [[dsp::reg("AC1.M")]] extern volatile uint16_t rAC1M;
//   uint16_t length [[dsp::reg("AC1.M")]] = 5; // in a function
//   [[dsp::rom(0x8000)]] void Reset();
//   [[dsp::instruction(0x8f00)]] void Set40();
//   [[dsp::word]] void Word(uint16_t word);
//   [[dsp::loop]] void BeginLoop(uint16_t word);
//   [[dsp::end_loop]] void EndLoop();
//   [[dsp::condition(5)]] bool Zero();
//   [[dsp::loader(0x80bc)]] void LoadData();
//   [[dsp::code(0)]] const uint16_t kVectors[16] = { ... };
//   [[dsp::code]] void (*const kCommands[])() = { ... };
//   [[dsp::entry]] void Start() { ... }
//
// The README describes them. In C before C23, they are __attribute__((dsp_port(0xfffe))) and so on.

#pragma once

#include <llvm/IR/GlobalObject.h>
#include <llvm/IR/Module.h>

#include <cstdint>
#include <optional>

namespace dsp {

// Makes Clang accept the attributes. They reach the IR as the names of sections.
void RegisterAttributes();

// Replaces the variables of functions that stand for ports or registers with global ones. This has
// to come before any optimization, so that both are the same to LLVM.
void BindVariables(llvm::Module& module);

// Marks the functions that the source declares as not returning, because LLVM finds more of them.
void MarkNoReturn(llvm::Module& module);

// Keeps LLVM from copying `asm volatile("")`, and with it the code around it, as it does with the
// test of a loop.
void MarkBarriers(llvm::Module& module);
bool IsDeclaredNoReturn(const llvm::Function& function);

std::optional< std::uint16_t > FindInterrupt(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindPort(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindRegister(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindRom(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindInstruction(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindLoader(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindCondition(const llvm::GlobalObject& object);
bool IsWord(const llvm::GlobalObject& object);
bool IsLoop(const llvm::GlobalObject& object);
bool IsEndLoop(const llvm::GlobalObject& object);
std::optional< std::uint16_t > FindCode(const llvm::GlobalObject& object);
// The line of a table in program memory, or 0 if it is from a header.
std::optional< std::uint16_t > FindTable(const llvm::GlobalObject& object);
bool IsEntry(const llvm::GlobalObject& object);

} // namespace dsp
