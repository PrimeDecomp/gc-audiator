// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/CEmitter.hpp"

#include <cassert>
#include <utility>

namespace dsp {
namespace {

constexpr std::uint16_t Code(ERegister reg) { return static_cast< std::uint16_t >(reg); }

} // namespace

// Conditions come in pairs that differ in the lowest bit.
ECondition Opposite(ECondition condition) {
  return static_cast< ECondition >(static_cast< std::uint16_t >(condition) ^ 1);
}

CEmitter::Label CEmitter::NewLabel() {
  mLabels.push_back(0xffff);
  return Label{mLabels.size() - 1};
}

void CEmitter::Bind(Label label) {
  mLabels[static_cast< std::size_t >(label)] = Address();
  mHeld.reset();
}

void CEmitter::BindToLast(Label label, std::uint16_t start) {
  std::uint16_t last = start;
  for (std::uint16_t at = start; at < Address();) {
    last = at;
    const std::uint16_t word = mCode.mWords[at];
    const bool hasOperand = (word >= 0x0060 && word < 0x00a0) ||
                            (word >= 0x00c0 && word < 0x0100) || ((word & 0xfe1f) == 0x0200) ||
                            (word & 0xfff0) == 0x0290 || (word & 0xfff0) == 0x02b0 ||
                            (word & 0xff00) == 0x1100 || (word & 0xff00) == 0x1600;
    at = static_cast< std::uint16_t >(at + (hasOperand ? 2 : 1));
  }

  mLabels[static_cast< std::size_t >(label)] = last;
  mHeld.reset();
}

// Forgets what $AX0.H holds. The functions that know better set it again.
void CEmitter::Word(std::uint16_t word) {
  mCode.mWords.push_back(word);
  mHeld.reset();
}

void CEmitter::Value(const SValue& value) {
  if (!value.IsNumber()) {
    const int number = static_cast< std::int16_t >(value.mNumber);
    mCode.mRelocations.push_back(
        {.mPosition = Address(),
         .mSymbol = value.mSymbol,
         .mAddend = value.mIsBytes ? number : number * 2,
         .mType = value.mIsBytes ? ERelocation::ByteAddress : ERelocation::WordAddress});
  }

  Word(value.IsNumber() ? value.mNumber : 0);
}

void CEmitter::AddressOf(Label label) {
  mFixups.push_back({mCode.mWords.size(), label});
  Word(0);
}

void CEmitter::LoadImmediate(ERegister to, const SValue& value) {
  Word(0x0080 | Code(to));
  Value(value);
}

void CEmitter::Load(ERegister to, const SValue& address) {
  if (to == ERegister::AX0H && mHeld == address) {
    return;
  }

  const auto held = mHeld;
  LoadVolatile(to, address);
  mHeld = to == ERegister::AX0H ? address : held;
}

void CEmitter::LoadVolatile(ERegister to, const SValue& address) {
  Word(0x00c0 | Code(to));
  Value(address);
}

void CEmitter::Store(const SValue& address, ERegister from) {
  const auto held = mHeld;
  Word(0x00e0 | Code(from));
  Value(address);
  if (from == ERegister::AX0H) {
    mHeld = address;
  } else if (held != address) {
    mHeld = held;
  }
}

void CEmitter::LoadIndirect(ERegister to, ERegister address, bool increment) {
  Word(0x1800 | increment << 8 | Code(address) << 5 | Code(to));
}

void CEmitter::StoreIndirect(ERegister address, ERegister from, bool increment) {
  Word(0x1a00 | increment << 8 | Code(address) << 5 | Code(from));
}

void CEmitter::MoveExtended(int accumulator, ERegister from) {
  assert(from == ERegister::AX0H || from == ERegister::AX1H);
  const auto held = mHeld;
  Word(0x6400 | (from == ERegister::AX1H) << 9 | accumulator << 8);
  mHeld = held;
}

void CEmitter::Clear(int accumulator) { Word(0x8100 | accumulator << 11); }

void CEmitter::Shift(int accumulator, int left, bool arithmetic) {
  if (left != 0) {
    const int direction = left > 0 ? 0 : 0x40;
    Word(0x1400 | accumulator << 8 | arithmetic << 7 | direction | (left & 0x3f));
  }
}

void CEmitter::AddImmediate(int accumulator, std::uint16_t value) {
  Word(0x0200 | accumulator << 8);
  Word(value);
}

void CEmitter::AndImmediate(int accumulator, std::uint16_t value) {
  Word(0x0240 | accumulator << 8);
  Word(value);
}

void CEmitter::Move(ERegister to, ERegister from) { Word(0x1c00 | Code(to) << 5 | Code(from)); }

void CEmitter::LoadPort(ERegister to, const SValue& address) {
  if (address.IsNumber() && address.mNumber >= 0xff00 && Code(to) >= Code(ERegister::AX0L)) {
    Word(0x2000 | (Code(to) & 7) << 8 | (address.mNumber & 0xff)); // lrs
  } else {
    LoadVolatile(to, address);
  }
}

void CEmitter::StorePort(const SValue& address, ERegister from) {
  if (address.IsNumber() && address.mNumber >= 0xff00 && Code(from) >= Code(ERegister::AC0L)) {
    Word(0x2800 | (Code(from) & 7) << 8 | (address.mNumber & 0xff)); // srs
  } else {
    Store(address, from);
  }
}

void CEmitter::StorePortImmediate(std::uint16_t address, const SValue& value) {
  assert(address >= 0xff00);
  Word(0x1600 | (address & 0xff)); // si
  Value(value);
}

void CEmitter::Jump(const SValue& address, ECondition condition) {
  Word(0x0290 | static_cast< std::uint16_t >(condition));
  Value(address);
}

void CEmitter::Call(const SValue& address) {
  Word(0x02bf);
  Value(address);
}

void CEmitter::Jump(Label label, ECondition condition) {
  Word(0x0290 | static_cast< std::uint16_t >(condition));
  AddressOf(label);
}

SCode CEmitter::Finish(std::uint32_t section) {
  for (const SFixup& fixup : mFixups) {
    const std::uint16_t address = mLabels[static_cast< std::size_t >(fixup.mLabel)];
    assert(address != 0xffff);
    mCode.mRelocations.push_back({.mPosition = static_cast< std::uint32_t >(fixup.mPosition),
                                  .mSymbol = section,
                                  .mAddend = address * 2,
                                  .mType = ERelocation::WordAddress});
  }

  mFixups.clear();
  return std::move(mCode);
}

} // namespace dsp
