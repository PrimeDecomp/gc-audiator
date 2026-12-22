// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/Linker.hpp"

#include "DspCompiler/CEmitter.hpp"

#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Demangle/Demangle.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>

namespace dsp {
namespace {

using Register = ERegister;

constexpr std::uint16_t kEntry = 0x10;
constexpr std::size_t kProgramWords = 0x1000;
constexpr std::size_t kDataWords = 0x1000;
constexpr int kCallDepth = 8; // the hardware's call stack

// A section or symbol of one of the objects.
struct SPlace {
  std::size_t mObject;
  std::size_t mIndex;
  auto operator<=>(const SPlace&) const = default;
};

// How code uses a function. Pointers are addresses in tables and in instructions.
enum class EUse { Call, Jump, Pointer };

struct SUse {
  SPlace mSection;
  EUse mUse;
};

// A function or table in the program. Handlers have their own copies of those that other code uses
// too.
struct SInstance {
  SPlace mSection;
  std::size_t mRoot;
  std::vector< std::pair< std::size_t, EUse > > mCallees{};
  std::uint32_t mFrameSize = 0;
  std::uint32_t mFrame = 0;
  std::uint32_t mAddress = 0;
  bool mFallsThrough = false; // into the next one, without its last jump
};

class CLinker {
public:
  explicit CLinker(const std::vector< SObject >& objects) : mObjects(objects) {}

  llvm::Expected< SProgram > Run();

private:
  void Fail(const llvm::Twine& message);
  const SSection& Section(SPlace place) { return mObjects[place.mObject].mSections[place.mIndex]; }
  const SSymbol& Symbol(SPlace place) { return mObjects[place.mObject].mSymbols[place.mIndex]; }
  std::string SymbolName(SPlace section);
  std::string Name(SPlace section) { return llvm::demangle(SymbolName(section)); }

  void CollectSymbols();
  void FindRoots();
  SPlace Resolve(std::size_t object, std::size_t symbol);
  void Reach(std::size_t root);
  void FollowRelocations(SPlace section, std::vector< SUse >& found);
  bool EndsWithJumpTo(SPlace section, SPlace target);
  std::uint32_t SizeOf(const SInstance& instance);
  void PlaceData();
  int PlaceFrames(std::size_t instance, std::uint32_t base, int depth, EUse use);
  int PlacePointers();
  void CheckPorts();

  std::vector< std::uint16_t > Relocate(SPlace section, const SInstance* instance);
  void Assemble();
  void PlaceFixed();
  SProgram Describe();

  const std::vector< SObject >& mObjects;
  std::string mError;
  std::map< std::string, SPlace > mGlobals;
  std::vector< SPlace > mRoots; // the start, then handlers
  std::map< std::uint16_t, std::size_t > mHandlers;
  std::map< SPlace, std::uint32_t > mFrameSizes; // by function
  std::vector< SInstance > mInstances;
  std::vector< std::map< SPlace, std::size_t > > mReached; // instances for each root
  std::set< std::size_t > mPointers;                       // instances whose address something has
  std::set< SPlace > mUsedData;
  std::map< SPlace, std::uint32_t > mData; // addresses
  // What the linker tells the startup code. The value takes the place of an address in bytes.
  std::map< std::string, std::uint32_t > mLinkerSymbols{{"__dsp_data_load", 0},
                                                        {"__dsp_data_words", 0},
                                                        {"__dsp_zero_words", 0},
                                                        {"__dsp_interrupts", 0}};
  bool mHasSetup = false; // whether something uses them
  std::uint32_t mInitializedWords = 0;
  std::uint32_t mZeroedWords = 0;
  std::uint32_t mDataEnd = 0;
  std::vector< std::pair< std::size_t, EUse > > mActive;
  std::vector< std::uint16_t > mProgram;
};

// Only the first error counts.
void CLinker::Fail(const llvm::Twine& message) {
  if (mError.empty()) {
    mError = message.str();
  }
}

std::string CLinker::SymbolName(SPlace section) {
  for (const SSymbol& symbol : mObjects[section.mObject].mSymbols) {
    if (symbol.mSection == section.mIndex && symbol.mType != ESymbol::Section) {
      return symbol.mName;
    }
  }

  return Section(section).mName;
}

void CLinker::CollectSymbols() {
  for (std::size_t i = 0; i < mObjects.size(); ++i) {
    for (std::size_t j = 0; j < mObjects[i].mSymbols.size(); ++j) {
      const SSymbol& symbol = mObjects[i].mSymbols[j];
      if (symbol.mBinding == EBinding::Local || symbol.mSection == SSymbol::kUndefined) {
        continue;
      }

      const auto [found, isNew] = mGlobals.emplace(symbol.mName, SPlace{i, j});
      if (isNew || symbol.mBinding == EBinding::Weak) {
        continue;
      }

      if (Symbol(found->second).mBinding != EBinding::Weak) {
        Fail(llvm::demangle(symbol.mName) + " is defined in " +
             mObjects[found->second.mObject].mPath + " and " + mObjects[i].mPath);
      }

      found->second = {i, j};
    }

    for (const SSection& section : mObjects[i].mSections) {
      if (section.mKind == ESection::Frame) {
        mFrameSizes[{i, section.mFunction}] = section.mSize;
      }
    }
  }
}

void CLinker::FindRoots() {
  std::vector< SPlace > starts;
  std::map< std::uint16_t, SPlace > handlers;
  for (std::size_t i = 0; i < mObjects.size(); ++i) {
    for (std::size_t j = 0; j < mObjects[i].mSections.size(); ++j) {
      const SSection& section = mObjects[i].mSections[j];
      if (section.mKind == ESection::Entry) {
        starts.push_back({i, j});
      } else if (section.mKind == ESection::Interrupt) {
        if (section.mNumber < 1 || section.mNumber > 7 ||
            !handlers.emplace(section.mNumber, SPlace{i, j}).second) {
          Fail("interrupt " + llvm::Twine(section.mNumber) + " has several handlers");
        }
      }
    }
  }

  if (starts.empty()) {
    Fail("there is no entry function; the SDK's library has the one that calls main");
    return;
  }

  if (starts.size() > 1) {
    Fail("there is more than one entry function");
  }

  mRoots.push_back(starts.front());
  for (const auto& [number, handler] : handlers) {
    mHandlers[number] = mRoots.size();
    mRoots.push_back(handler);
  }
}

// The definition of a symbol. After an error, returns the symbol itself.
SPlace CLinker::Resolve(std::size_t object, std::size_t index) {
  const SSymbol& symbol = Symbol({object, index});
  if (symbol.mBinding != EBinding::Local) {
    if (const auto found = mGlobals.find(symbol.mName); found != mGlobals.end()) {
      return found->second;
    }
  }

  if (symbol.mSection == SSymbol::kUndefined && !mLinkerSymbols.contains(symbol.mName)) {
    llvm::StringRef name = symbol.mName;
    const bool isFunction = name.consume_back(".frame") || symbol.mType == ESymbol::Function;
    Fail(mObjects[object].mPath + ": undefined " + (isFunction ? "function " : "variable ") +
         llvm::demangle(name.str()));
  }

  return {object, index};
}

// Finds the functions that a section calls, and the data that it uses.
void CLinker::FollowRelocations(SPlace place, std::vector< SUse >& found) {
  for (const SRelocation& relocation : Section(place).mRelocations) {
    const SPlace target = Resolve(place.mObject, relocation.mSymbol);
    const SSymbol& symbol = Symbol(target);
    if (!mError.empty()) {
      return;
    }

    if (symbol.mSection == SSymbol::kUndefined) {
      mHasSetup = true;
      continue;
    }

    if (symbol.mType == ESymbol::Section || symbol.mSection == SSymbol::kAbsolute) {
      continue;
    }

    const SPlace section{target.mObject, symbol.mSection};
    if (Section(section).mKind == ESection::Frame) {
      if (relocation.mAddend < 0 ||
          static_cast< std::uint32_t >(relocation.mAddend) / 2 >= symbol.mSize) {
        Fail(Name(place) + " is compiled for other parameters of " +
             Name({section.mObject, Section(section).mFunction}));
      }

      continue;
    }

    if (Section(section).mKind == ESection::Interrupt) {
      Fail("interrupt handlers cannot be called: " + Name(section));
      return;
    }

    // The word before an address tells jumps and calls, with any condition, from other uses.
    EUse use = EUse::Pointer;
    if (Section(place).IsCode() && Section(place).mKind != ESection::Table &&
        relocation.mPosition != 0) {
      const std::uint16_t opcode = Section(place).mWords[relocation.mPosition - 1] & 0xfff0;
      use = opcode == 0x02b0 ? EUse::Call : opcode == 0x0290 ? EUse::Jump : EUse::Pointer;
    }

    found.push_back({section, use});
  }
}

// Interrupts can come at any time, so whatever a handler calls must not be in use elsewhere.
void CLinker::Reach(std::size_t root) {
  std::map< SPlace, std::size_t >& reached = mReached.emplace_back();
  const auto add = [&](SPlace section) {
    const auto [found, isNew] = reached.emplace(section, mInstances.size());
    if (isNew) {
      mInstances.push_back(
          {.mSection = section, .mRoot = root, .mFrameSize = mFrameSizes[section]});
    }

    return found->second;
  };

  add(mRoots[root]);
  std::vector< SPlace > data;
  const auto addData = [&](SPlace section) {
    if (mUsedData.insert(section).second) {
      data.push_back(section);
    }
  };

  if (root == 0) {
    for (std::size_t i = 0; i < mObjects.size(); ++i) {
      for (std::size_t j = 0; j < mObjects[i].mSections.size(); ++j) {
        const SSection& section = mObjects[i].mSections[j];
        if (section.mKind == ESection::Fixed) {
          addData({i, j});
        } else if (section.mIsKept) {
          mPointers.insert(add({i, j}));
        }
      }
    }
  }

  // Constants at fixed addresses can lead to more functions, so both take turns.
  std::vector< SUse > found;
  std::size_t next = reached.begin()->second;
  while (mError.empty() && (next < mInstances.size() || !data.empty())) {
    found.clear();
    if (next < mInstances.size()) {
      const std::size_t caller = next++;
      FollowRelocations(mInstances[caller].mSection, found);
      for (const auto [section, use] : found) {
        if (!Section(section).IsCode()) {
          addData(section);
          continue;
        }

        const std::pair callee(add(section), use);
        if (!llvm::is_contained(mInstances[caller].mCallees, callee)) {
          mInstances[caller].mCallees.push_back(callee);
        }
      }

      continue;
    }

    const SPlace section = data.back();
    data.pop_back();
    FollowRelocations(section, found);
    for (const auto [target, use] : found) {
      if (!Section(target).IsCode()) {
        addData(target);
      } else if (Section(section).mKind == ESection::Fixed) {
        mPointers.insert(add(target));
      } else {
        Fail("pointers to functions are not supported in data memory: " + Name(target));
      }
    }
  }
}

// Variables with an initial value come first, then those that start as zero.
void CLinker::PlaceData() {
  std::uint32_t next = 0;
  for (const ESection kind : {ESection::Data, ESection::Zero}) {
    for (const SPlace section : mUsedData) {
      if (Section(section).mKind == kind) {
        mData[section] = next;
        next += Section(section).mSize;
      }
    }

    if (kind == ESection::Data) {
      mInitializedWords = next;
    }
  }

  mZeroedWords = next - mInitializedWords;
  mDataEnd = next;
  if (next > kDataWords) {
    Fail("global variables do not fit in data memory");
  }

  if (next != 0 && !mHasSetup) {
    Fail("the entry function does not set up global variables");
  }
}

// Puts each function's frame after those of everything that can call it. Returns the deepest call.
int CLinker::PlaceFrames(std::size_t index, std::uint32_t base, int depth, EUse use) {
  // Going around in circles is fine with jumps, if no function on the way has variables.
  const auto isActive = [&](const auto& active) { return active.first == index; };
  const auto circle = llvm::find_if(mActive, isActive);
  if (circle != mActive.end()) {
    bool isLoop = use == EUse::Jump;
    for (auto active = circle; active != mActive.end(); ++active) {
      isLoop &= mInstances[active->first].mFrameSize == 0;
      isLoop &= active == circle || active->second == EUse::Jump;
    }

    if (!isLoop) {
      Fail("recursion is not supported: " + Name(mInstances[index].mSection));
    }

    return depth;
  }

  SInstance& instance = mInstances[index];
  if (depth > kCallDepth) {
    Fail("calls and interrupts can fill the DSP's call stack: " + Name(instance.mSection));
  }

  instance.mFrame = std::max(instance.mFrame, base);
  const std::uint32_t end = instance.mFrame + instance.mFrameSize;
  if (end > kDataWords) {
    Fail("variables do not fit in data memory");
  }

  if (!mError.empty()) {
    return depth;
  }

  mDataEnd = std::max(mDataEnd, end);
  mActive.emplace_back(index, use);
  int deepest = depth;
  for (const auto [callee, calleeUse] : instance.mCallees) {
    if (calleeUse == EUse::Pointer) {
      mPointers.insert(callee);
      continue;
    }

    const int calleeDepth = calleeUse == EUse::Call ? depth + 1 : depth;
    deepest = std::max(deepest, PlaceFrames(callee, end, calleeDepth, calleeUse));
  }

  mActive.pop_back();
  return deepest;
}

// Nothing is known about when functions are called through pointers, so that their variables come
// after all others.
int CLinker::PlacePointers() {
  int deepest = 0;
  std::set< std::size_t > placed;
  while (mError.empty() && placed.size() != mPointers.size()) {
    for (const std::size_t pointer : std::set(mPointers)) {
      if (placed.insert(pointer).second &&
          Section(mInstances[pointer].mSection).mKind != ESection::Table) {
        deepest = std::max(deepest, PlaceFrames(pointer, mDataEnd, 1, EUse::Call));
      } else {
        // What a table has can be called too.
        for (const auto& callee : mInstances[pointer].mCallees) {
          if (Section(mInstances[pointer].mSection).mKind == ESection::Table) {
            mPointers.insert(callee.first);
          }
        }
      }
    }
  }

  return deepest;
}

// Ports in data memory are for buffers that something else uses too.
void CLinker::CheckPorts() {
  for (const SObject& object : mObjects) {
    for (const SSymbol& symbol : object.mSymbols) {
      if (symbol.mSection == SSymbol::kAbsolute && symbol.mAddress < mDataEnd) {
        Fail("port " + llvm::demangle(symbol.mName) +
             " is in the data memory that variables use, up to 0x" + llvm::utohexstr(mDataEnd));
      }
    }
  }
}

std::vector< std::uint16_t > CLinker::Relocate(SPlace place, const SInstance* instance) {
  std::vector< std::uint16_t > words = Section(place).mWords;
  for (const SRelocation& relocation : Section(place).mRelocations) {
    const SPlace target = Resolve(place.mObject, relocation.mSymbol);
    const SPlace section{target.mObject, Symbol(target).mSection};
    std::uint32_t address = 0;
    if (Symbol(target).mSection == SSymbol::kUndefined) {
      // The value is in mLinkerSymbols.
    } else if (Symbol(target).mSection == SSymbol::kAbsolute) {
      address = Symbol(target).mAddress;
    } else if (section == place && instance) {
      address = instance->mAddress;
    } else if (const auto data = mData.find(section); data != mData.end()) {
      address = data->second;
    } else {
      const bool isFrame = Section(section).mKind == ESection::Frame;
      const SPlace function =
          isFrame ? SPlace{section.mObject, Section(section).mFunction} : section;
      const auto& reached = mReached[instance ? instance->mRoot : 0];
      const auto found = reached.find(function);
      if (found == reached.end()) {
        Fail("bad relocation in " + Name(place));
        break;
      }

      const SInstance& other = mInstances[found->second];
      address = isFrame ? other.mFrame : other.mAddress;
    }

    const bool isLinkerSymbol = Symbol(target).mSection == SSymbol::kUndefined;
    const std::uint32_t base =
        isLinkerSymbol ? mLinkerSymbols.at(Symbol(target).mName) : address * 2;
    const std::int32_t bytes = static_cast< std::int32_t >(base) + relocation.mAddend;
    words[relocation.mPosition] = static_cast< std::uint16_t >(
        relocation.mType == ERelocation::WordAddress ? bytes >> 1 : bytes);
  }

  return words;
}

// Vectors, the start, then functions as they are in the objects, and initial values of variables.
// Whether the last instruction is a jump to the start of another function, which can be left out if
// that comes next.
bool CLinker::EndsWithJumpTo(SPlace section, SPlace target) {
  const std::vector< std::uint16_t >& words = Section(section).mWords;
  if (Section(section).mKind == ESection::Table || words.size() < 2 ||
      words[words.size() - 2] != 0x029f) {
    return false;
  }

  return llvm::any_of(Section(section).mRelocations, [&](const SRelocation& relocation) {
    const SPlace symbol = Resolve(section.mObject, relocation.mSymbol);
    return relocation.mPosition == words.size() - 1 && relocation.mAddend == 0 &&
           Symbol(symbol).mSection == target.mIndex && symbol.mObject == target.mObject;
  });
}

std::uint32_t CLinker::SizeOf(const SInstance& instance) {
  const auto words = static_cast< std::uint32_t >(Section(instance.mSection).mWords.size());
  return instance.mFallsThrough ? words - 2 : words;
}

void CLinker::Assemble() {
  std::vector< SInstance* > functions;
  for (SInstance& instance : mInstances) {
    functions.push_back(&instance);
  }

  std::ranges::stable_sort(functions, {}, [&](const SInstance* function) {
    return std::pair(function->mSection != mRoots[0], function->mSection);
  });

  std::uint32_t next = kEntry;
  for (std::size_t i = 0; i < functions.size(); ++i) {
    SInstance* function = functions[i];
    function->mFallsThrough = i + 1 < functions.size() &&
                              function->mRoot == functions[i + 1]->mRoot &&
                              EndsWithJumpTo(function->mSection, functions[i + 1]->mSection);
    function->mAddress = next;
    next += SizeOf(*function);
  }

  if (next + mInitializedWords > kProgramWords) {
    Fail("the program has " + llvm::Twine(next + mInitializedWords) + " words, but only " +
         llvm::Twine(kProgramWords) + " fit");
    return;
  }

  const auto addressOfRoot = [&](std::size_t root) {
    return static_cast< std::uint16_t >(mInstances[mReached[root].at(mRoots[root])].mAddress);
  };

  CEmitter vectors;
  for (std::uint16_t i = 0; i < kEntry / 2; ++i) {
    if (const auto handler = mHandlers.find(i); handler != mHandlers.end()) {
      vectors.Jump(addressOfRoot(handler->second));
    } else {
      vectors.Word(0x02ff); // rti
      vectors.Word(0x0000);
    }
  }

  mProgram = vectors.Finish(0).mWords;
  // The startup code finds the initial values after the functions.
  mLinkerSymbols["__dsp_data_load"] = next;
  mLinkerSymbols["__dsp_data_words"] = mInitializedWords;
  mLinkerSymbols["__dsp_zero_words"] = mZeroedWords;
  // $SR has one bit for interrupt 7, which the CPU sends, and one for the others.
  mLinkerSymbols["__dsp_interrupts"] =
      (mHandlers.contains(7) ? 1 : 0) |
      (!mHandlers.empty() && mHandlers.begin()->first != 7 ? 2 : 0);
  for (const SInstance* function : functions) {
    std::vector< std::uint16_t > words = Relocate(function->mSection, function);
    words.resize(SizeOf(*function));
    llvm::append_range(mProgram, words);
  }

  for (const SPlace section : mUsedData) {
    if (Section(section).mKind == ESection::Data) {
      llvm::append_range(mProgram, Relocate(section, nullptr));
    }
  }
}

// Puts words at fixed addresses into the program: over the vectors, or after everything else.
void CLinker::PlaceFixed() {
  std::vector< SPlace > sections;
  llvm::copy_if(mUsedData, std::back_inserter(sections),
                [&](SPlace section) { return Section(section).mKind == ESection::Fixed; });
  std::ranges::stable_sort(sections, {}, [&](SPlace section) { return Section(section).mNumber; });
  std::size_t vectors = 0;
  for (const SPlace section : sections) {
    const std::vector< std::uint16_t > words = Relocate(section, nullptr);
    const std::size_t address = Section(section).mNumber;
    const std::size_t end = address + words.size();
    const bool isVector = end <= kEntry && address >= vectors && mHandlers.empty();
    if (end > kProgramWords || !(isVector || address >= mProgram.size())) {
      Fail("constants at 0x" + llvm::utohexstr(address) + " overlap the program");
      return;
    }

    mProgram.resize(std::max(mProgram.size(), end));
    std::ranges::copy(words, mProgram.begin() + static_cast< std::ptrdiff_t >(address));
    vectors = end;
  }

  // The CPU sends programs by DMA, in blocks of 32 bytes.
  mProgram.resize((mProgram.size() + 15) / 16 * 16);
}

SProgram CLinker::Describe() {
  SProgram program;
  program.mWords = std::move(mProgram);
  program.mDataWords = mDataEnd;
  program.mInitializedWords = mInitializedWords;
  const auto locate = [&](SPlace section, std::uint32_t address) {
    return SLocation{Name(section), address, Section(section).mSize,
                     mObjects[section.mObject].mPath, SymbolName(section)};
  };

  std::vector< const SInstance* > functions;
  for (const SInstance& instance : mInstances) {
    functions.push_back(&instance);
  }

  std::ranges::sort(functions, {}, &SInstance::mAddress);
  for (const SInstance* function : functions) {
    SLocation location = locate(function->mSection, function->mAddress);
    location.mSize = SizeOf(*function);
    const bool isTable = Section(function->mSection).mKind == ESection::Table;
    (isTable ? program.mConstants : program.mFunctions).push_back(std::move(location));
    if (function->mFrameSize != 0) {
      const std::string name = SymbolName(function->mSection);
      program.mFrames.push_back({llvm::demangle(name), function->mFrame, function->mFrameSize,
                                 mObjects[function->mSection.mObject].mPath, name + ".frame"});
    }
  }

  for (const auto& [number, root] : mHandlers) {
    program.mHandlers.emplace(
        number, locate(mRoots[root], mInstances[mReached[root].at(mRoots[root])].mAddress));
  }

  program.mEntry = kEntry; // the startup, or the entry function
  for (const auto& [section, address] : mData) {
    program.mVariables.push_back(locate(section, address));
  }

  std::ranges::sort(program.mVariables, {}, &SLocation::mAddress);
  std::set< std::pair< std::uint32_t, std::string > > ports;
  for (const SPlace section : mUsedData) {
    if (Section(section).mKind == ESection::Fixed) {
      program.mConstants.push_back(locate(section, Section(section).mNumber));
    }
  }

  for (const SObject& object : mObjects) {
    for (const SSymbol& symbol : object.mSymbols) {
      const std::string name = llvm::demangle(symbol.mName);
      if (symbol.mSection == SSymbol::kAbsolute && ports.emplace(symbol.mAddress, name).second) {
        program.mPorts.push_back({name, symbol.mAddress, symbol.mSize, object.mPath, symbol.mName});
      }
    }
  }

  std::ranges::stable_sort(program.mPorts, {}, &SLocation::mAddress);
  return program;
}

llvm::Expected< SProgram > CLinker::Run() {
  CollectSymbols();
  FindRoots();
  for (std::size_t i = 0; i < mRoots.size() && mError.empty(); ++i) {
    Reach(i);
  }

  if (mError.empty()) {
    PlaceData();
    int depth = -1; // nothing calls the start, so it takes no place on the call stack
    // Handlers can interrupt each other too.
    for (std::size_t i = 0; i < mRoots.size() && mError.empty(); ++i) {
      depth = PlaceFrames(mReached[i].at(mRoots[i]), mDataEnd, depth + 1, EUse::Call);
      depth = std::max(depth, PlacePointers());
    }

    CheckPorts();
  }

  if (mError.empty()) {
    Assemble();
  }

  if (mError.empty()) {
    PlaceFixed();
  }

  if (!mError.empty()) {
    return llvm::createStringError(mError);
  }

  return Describe();
}

} // namespace

llvm::Expected< SProgram > Link(const std::vector< SObject >& objects) {
  return CLinker(objects).Run();
}

} // namespace dsp
