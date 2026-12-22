// SPDX-License-Identifier: GPL-2.0-or-later
//
// Writes DSP instructions as words, with relocations for addresses that are not known yet.

#pragma once

#include "DspCompiler/Object.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace dsp {

enum class ERegister : std::uint16_t {
  AR0 = 0x00,
  AR1 = 0x01,
  WR0 = 0x08,
  CR = 0x12,
  AX0L = 0x18,
  AX1L = 0x19,
  AX0H = 0x1a,
  AX1H = 0x1b,
  AC0L = 0x1c,
  AC1L = 0x1d,
  AC0M = 0x1e,
  AC1M = 0x1f,
  ACC0 = 0x20, // whole accumulators, which are not operands
  ACC1 = 0x21,
};

enum class ECondition : std::uint16_t {
  GreaterEqual = 0,
  Less = 1,
  Greater = 2,
  LessEqual = 3,
  NotEqual = 4,
  Equal = 5,
  NotLogicZero = 12,
  LogicZero = 13,
  Always = 15,
};

ECondition Opposite(ECondition condition);

// A word that is known, or that the linker finds out: the word or byte address of a symbol, plus a
// number of the same unit.
struct SValue {
  static constexpr std::uint32_t kNoSymbol = 0xffffffff;

  SValue(std::uint16_t number = 0) : mNumber(number) {}
  SValue(std::uint32_t symbol, std::uint16_t number, bool isBytes = false)
  : mNumber(number), mIsBytes(isBytes), mSymbol(symbol) {}

  bool IsNumber() const { return mSymbol == kNoSymbol; }
  SValue operator+(int number) const {
    return {mSymbol, static_cast< std::uint16_t >(mNumber + number), mIsBytes};
  }

  bool operator==(const SValue&) const = default;

  std::uint16_t mNumber;
  bool mIsBytes = false;
  std::uint32_t mSymbol = kNoSymbol;
};

struct SCode {
  std::vector< std::uint16_t > mWords;
  std::vector< SRelocation > mRelocations;
};

// TIMING: instructions are chosen without regard to their cycles. Measured on a Wii, most take one
// for every word, so short code is also fast. Exceptions are ILRR with 3, and CALL and RET with 4.
class CEmitter {
public:
  enum class Label : std::size_t {};

  Label NewLabel();
  void Bind(Label label);
  // Binds the label to the last instruction of those that start at an address.
  void BindToLast(Label label, std::uint16_t start);
  std::uint16_t Address() const { return static_cast< std::uint16_t >(mCode.mWords.size()); }

  void Word(std::uint16_t word);
  void Value(const SValue& value);
  void AddressOf(Label label);

  void LoadImmediate(ERegister to, const SValue& value);
  // Leaves out loads of what is already in $AX0.H, so not for memory that something else changes.
  void Load(ERegister to, const SValue& address);
  void LoadVolatile(ERegister to, const SValue& address);
  void Store(const SValue& address, ERegister from);
  void LoadIndirect(ERegister to, ERegister address, bool increment);
  void StoreIndirect(ERegister address, ERegister from, bool increment);
  // Sets the accumulator to $AX0.H or $AX1.H, sign extended, with the low part cleared.
  void MoveExtended(int accumulator, ERegister from);
  void Clear(int accumulator);
  void Shift(int accumulator, int left, bool arithmetic); // negative shifts right
  void AddImmediate(int accumulator, std::uint16_t value);
  void AndImmediate(int accumulator, std::uint16_t value);
  void Move(ERegister to, ERegister from);
  // Hardware registers, at 0xff00 and up, have shorter instructions for some registers.
  void LoadPort(ERegister to, const SValue& address);
  void StorePort(const SValue& address, ERegister from);
  void StorePortImmediate(std::uint16_t address, const SValue& value);
  void Jump(Label label, ECondition condition = ECondition::Always);
  void Jump(const SValue& address, ECondition condition = ECondition::Always);
  void Call(const SValue& address);
  void Return() { Word(0x02df); }
  void Halt() { Word(0x0021); }

  // Labels become relocations to the symbol of the section. All of them have to be bound.
  SCode Finish(std::uint32_t section);

private:
  struct SFixup {
    std::size_t mPosition;
    Label mLabel;
  };

  SCode mCode;
  std::optional< SValue > mHeld; // the address whose word is known to be in $AX0.H
  std::vector< std::uint16_t > mLabels;
  std::vector< SFixup > mFixups;
};

} // namespace dsp
