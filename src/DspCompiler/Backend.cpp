// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/Backend.hpp"

#include "DspCompiler/Attributes.hpp"
#include "DspCompiler/CEmitter.hpp"

#include <llvm/ADT/STLExtras.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Transforms/Utils/IntegerDivision.h>
#include <llvm/Transforms/Utils/Local.h>

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>

namespace dsp {
namespace {

using Register = ERegister;

constexpr std::size_t kDataWords = 0x1000;

// What a handler has to keep: address registers 0 and 1, the high parts of the accumulators, the
// product, and everything from $AX0.L to $AC1.M. The hardware keeps the program counter and $SR.
constexpr std::uint16_t kSaved[] = {0x00, 0x01, 0x10, 0x11, 0x14, 0x15, 0x16, 0x17,
                                    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f};

constexpr Register kMiddle[] = {Register::AC0M, Register::AC1M};
constexpr Register kLow[] = {Register::AC0L, Register::AC1L};

// A word of a value: known, or in data memory.
struct SOperand {
  bool mIsConstant;
  SValue mValue; // or the address
};

// A value that is known, or the address of a symbol, as in SValue.
struct SConstant {
  std::uint64_t mNumber = 0;
  std::uint32_t mSymbol = SValue::kNoSymbol;
  bool mIsBytes = false;

  bool IsNumber() const { return mSymbol == SValue::kNoSymbol; }
  SValue Low() const { return {mSymbol, static_cast< std::uint16_t >(mNumber), mIsBytes}; }
  bool IsPort() const { return IsNumber() && mNumber >= 0xff00; }
};

// Where the variables of the current function are in its frame.
struct SFrame {
  std::map< const llvm::Value*, std::uint16_t > mSlots;
  std::map< const llvm::Value*, std::uint16_t > mTemporaries; // for phis
  std::uint16_t mSavedSlot = 0;                               // for handlers
  std::uint32_t mSymbol = 0;
  std::uint32_t mSize = 0;
};

// In an accumulator, a value of up to 16 bits is in the middle part, and a larger one in the middle
// and low parts. Bits above the value's width mean nothing in memory; loads extend when it matters.
class CCodeGenerator {
public:
  explicit CCodeGenerator(llvm::Module& module)
  : mModule(module), mLayout(module.getDataLayout()) {}

  llvm::Expected< SObject > Run();

private:
  void Fail(const llvm::Value* where, const llvm::Twine& message);

  void RemoveUnused();
  void ExpandOverflowTests();
  void ExpandDivisions();
  void EmitGlobal(const llvm::GlobalVariable& global);
  void PlaceFrame(const llvm::Function& function);
  SValue Temporary(const llvm::PHINode* phi);
  bool EmitInstruction(const llvm::CallInst& call, const llvm::Function& callee);
  void EmitTable(const llvm::GlobalVariable& table);
  std::vector< const llvm::GlobalObject* > OrderCode();
  void EmitFunction(const llvm::Function& function);

  std::uint32_t SymbolOf(const llvm::GlobalObject& global);
  std::uint32_t FrameOf(const llvm::Function& function);
  std::uint32_t AddSection(SSection section, const llvm::GlobalObject& global);
  std::uint16_t ReturnWords(const llvm::Function& function);

  int Width(const llvm::Value* value);
  int Words(const llvm::Value* value) { return Width(value) > 16 ? 2 : 1; }
  std::uint16_t WordOffset(const llvm::Value* where, const llvm::APInt& bytes);
  std::optional< SConstant > Evaluate(const llvm::Value* value);
  std::optional< std::uint64_t > EvaluateNumber(const llvm::Value* value);
  void Initialize(const llvm::Constant* constant, std::uint64_t offset, SSection& section);
  SValue Slot(const llvm::Value* value);
  SOperand Operand(const llvm::Value* value, int word);

  void LoadWord(Register to, SOperand from);
  void CopyWords(SValue to, const llvm::Value* from);
  void LoadRaw(int accumulator, const llvm::Value* value); // whatever is above its width
  void LoadExtended(int accumulator, const llvm::Value* value, bool isSigned);
  void StoreResult(const llvm::Value* value, int accumulator);
  void LoadAmount(const llvm::Value* amount); // into $AC1.M

  ECondition EmitCompare(llvm::CmpInst::Predicate predicate, const llvm::Value* left,
                         const llvm::Value* right);
  ECondition EmitCondition(const llvm::Value* condition);
  bool NeedsCopies(const llvm::BasicBlock* to);
  const llvm::BasicBlock* Destination(const llvm::BasicBlock* block);
  void EmitJump(const llvm::BasicBlock* to, ECondition condition = ECondition::Always);
  void EmitEdge(const llvm::BasicBlock* from, const llvm::BasicBlock* to);
  void EmitBranch(const llvm::CondBrInst& branch);
  void EmitCallTo(const llvm::Function& callee, bool isJump, ECondition condition);

  // Register variables. A direct load is one that becomes part of the instruction that uses it.
  std::optional< Register > RegisterOf(const llvm::Value* pointer);
  std::optional< Register > DirectRegister(const llvm::Value* value);
  bool IsUsedDirectly(const llvm::LoadInst& load);
  bool EmitDirectStore(const llvm::StoreInst& store);
  std::optional< ECondition > EmitDirectTest(const llvm::Value* condition);
  void EmitSelect(const llvm::Value* result, ECondition condition, const llvm::Value* whenTrue,
                  const llvm::Value* whenFalse);
  void EmitBinary(const llvm::BinaryOperator& operation);
  void EmitShift(const llvm::Value* result, unsigned opcode, const llvm::Value* value,
                 const llvm::Value* amount);
  void EmitMultiply(const llvm::BinaryOperator& operation);
  void EmitCast(const llvm::CastInst& cast);
  void EmitAddress(const llvm::GetElementPtrInst& address);
  void EmitMemory(const llvm::Value* where, const llvm::Value* pointer, const llvm::Value* value,
                  bool isStore);
  void EmitCall(const llvm::CallInst& call);
  void EmitIntrinsic(const llvm::IntrinsicInst& call);
  void EmitBlockCopy(const llvm::MemIntrinsic& copy);
  void EmitSwitch(const llvm::SwitchInst& branch);
  void Emit(const llvm::Instruction& instruction);

  llvm::Module& mModule;
  const llvm::DataLayout& mLayout;
  SObject mObject;
  CEmitter mOut; // for the current function
  std::string mError;
  std::map< const llvm::Value*, std::uint32_t > mSymbols;
  std::map< const llvm::Function*, std::uint32_t > mFrameSymbols;
  std::map< const llvm::Value*, Register > mRegisters;
  SFrame mFrame;
  std::vector< std::pair< CEmitter::Label, std::uint16_t > > mLoops; // ends, and first addresses
  std::map< const llvm::BasicBlock*, CEmitter::Label > mBlocks;
  const llvm::Function* mFunction = nullptr;
  const llvm::BasicBlock* mNextBlock = nullptr;
  std::set< const llvm::GlobalValue* > mKept; // with the attribute retain
  std::optional< std::uint16_t > mExitEnd; // after the last jump to a function that does not return
  std::optional< std::uint16_t > mTailEnd; // after the last jump that takes the place of a return
  bool mAllowsCode = false; // whether a constant can be the address of a function or table
};

// Only the first error counts, so code generation simply carries on after one.
void CCodeGenerator::Fail(const llvm::Value* where, const llvm::Twine& message) {
  if (!mError.empty()) {
    return;
  }

  llvm::raw_string_ostream out(mError);
  const auto* instruction = llvm::dyn_cast_or_null< llvm::Instruction >(where);
  if (instruction && instruction->getDebugLoc()) {
    out << instruction->getDebugLoc()->getFilename() << ':' << instruction->getDebugLoc().getLine()
        << ": ";
  } else if (mFunction) {
    out << "in " << mFunction->getName() << ": ";
  }

  out << message;
  if (where) {
    out << ":";
    if (!llvm::isa< llvm::Instruction >(where)) {
      out << ' ';
    }

    where->print(out);
  }
}

// Without optimization, Clang leaves values behind that nothing uses.
void CCodeGenerator::RemoveUnused() {
  for (llvm::Function& function : mModule) {
    for (llvm::BasicBlock& block : function) {
      for (llvm::Instruction& instruction : llvm::make_early_inc_range(llvm::reverse(block))) {
        if (llvm::isInstructionTriviallyDead(&instruction)) {
          instruction.eraseFromParent();
        }
      }
    }
  }
}

// LLVM recognizes tests for overflow and makes them one operation with two results.
void CCodeGenerator::ExpandOverflowTests() {
  std::vector< llvm::WithOverflowInst* > tests;
  for (llvm::Function& function : mModule) {
    for (llvm::Instruction& instruction : llvm::instructions(function)) {
      if (auto* test = llvm::dyn_cast< llvm::WithOverflowInst >(&instruction)) {
        tests.push_back(test);
      }
    }
  }

  for (llvm::WithOverflowInst* test : tests) {
    llvm::IRBuilder<> builder(test);
    llvm::Value* left = test->getLHS();
    llvm::Value* right = test->getRHS();
    llvm::Type* type = left->getType();
    llvm::Value* zero = llvm::ConstantInt::get(type, 0);
    llvm::Value* result = builder.CreateBinOp(test->getBinaryOp(), left, right);

    // Unsigned results wrap around past an operand. Signed ones move the wrong way.
    llvm::Value* hasOverflow = nullptr;
    switch (test->getIntrinsicID()) {
    case llvm::Intrinsic::uadd_with_overflow:
      hasOverflow = builder.CreateICmpULT(result, left);
      break;
    case llvm::Intrinsic::usub_with_overflow:
      hasOverflow = builder.CreateICmpULT(left, right);
      break;
    case llvm::Intrinsic::sadd_with_overflow:
      hasOverflow = builder.CreateXor(builder.CreateICmpSLT(result, left),
                                      builder.CreateICmpSLT(right, zero));
      break;
    case llvm::Intrinsic::ssub_with_overflow:
      hasOverflow = builder.CreateXor(builder.CreateICmpSLT(left, right),
                                      builder.CreateICmpSLT(result, zero));
      break;
    case llvm::Intrinsic::umul_with_overflow: {
      // Dividing the product gives back the other factor if nothing was lost.
      llvm::Value* isZero = builder.CreateICmpEQ(right, zero);
      llvm::Value* divisor = builder.CreateOr(right, builder.CreateZExt(isZero, type));
      hasOverflow =
          builder.CreateAnd(builder.CreateNot(isZero),
                            builder.CreateICmpNE(builder.CreateUDiv(result, divisor), left));
      break;
    }
    default:
      Fail(test, "unsupported function");
      return;
    }

    // The first part of the pair is the result, and the second is the test.
    for (llvm::User* user : llvm::make_early_inc_range(test->users())) {
      auto* part = llvm::dyn_cast< llvm::ExtractValueInst >(user);
      if (!part) {
        Fail(test, "unsupported function");
        return;
      }

      part->replaceAllUsesWith(part->getIndices()[0] == 0 ? result : hasOverflow);
      part->eraseFromParent();
    }

    test->eraseFromParent();
  }
}

// Divides in functions that all divisions of a kind share, in all objects, each of them a loop.
void CCodeGenerator::ExpandDivisions() {
  std::vector< llvm::BinaryOperator* > divisions;
  for (llvm::Function& function : mModule) {
    for (llvm::Instruction& instruction : llvm::instructions(function)) {
      auto* operation = llvm::dyn_cast< llvm::BinaryOperator >(&instruction);
      if (operation && operation->isIntDivRem() && operation->getType()->isIntegerTy() &&
          operation->getType()->getIntegerBitWidth() <= 32) {
        divisions.push_back(operation);
      }
    }
  }

  llvm::Type* wide = llvm::Type::getInt32Ty(mModule.getContext());
  std::map< unsigned, llvm::Function* > shared;
  for (llvm::BinaryOperator* operation : divisions) {
    const llvm::Instruction::BinaryOps opcode = operation->getOpcode();
    const bool isSigned = opcode == llvm::Instruction::SDiv || opcode == llvm::Instruction::SRem;
    llvm::Function*& function = shared[opcode];
    if (!function) {
      function = llvm::Function::Create(llvm::FunctionType::get(wide, {wide, wide}, false),
                                        llvm::GlobalValue::LinkOnceODRLinkage,
                                        llvm::Twine("dsp.") + operation->getOpcodeName(), mModule);
      llvm::IRBuilder<> body(llvm::BasicBlock::Create(mModule.getContext(), "", function));
      // Not through the builder, which could fold it.
      auto* division =
          llvm::BinaryOperator::Create(opcode, function->getArg(0), function->getArg(1));
      body.Insert(division);
      body.CreateRet(division);
      if (opcode == llvm::Instruction::UDiv || opcode == llvm::Instruction::SDiv) {
        llvm::expandDivision(division);
      } else {
        llvm::expandRemainder(division);
      }
    }

    llvm::IRBuilder<> builder(operation);
    llvm::Value* result = builder.CreateCall(
        function, {builder.CreateIntCast(operation->getOperand(0), wide, isSigned),
                   builder.CreateIntCast(operation->getOperand(1), wide, isSigned)});
    operation->replaceAllUsesWith(builder.CreateTrunc(result, operation->getType()));
    operation->eraseFromParent();
  }
}

int CCodeGenerator::Width(const llvm::Value* value) {
  const llvm::Type* type = value->getType();
  if (type->isPointerTy()) {
    return 16;
  }

  if (type->isIntegerTy() && type->getIntegerBitWidth() <= 32) {
    return static_cast< int >(type->getIntegerBitWidth());
  }

  Fail(value, "only integers of up to 32 bits and pointers are supported");
  return 16;
}

std::uint16_t CCodeGenerator::WordOffset(const llvm::Value* where, const llvm::APInt& bytes) {
  const std::int64_t offset = bytes.getSExtValue();
  if (offset % 2 != 0) {
    Fail(where, "the DSP cannot address single bytes");
  }

  return static_cast< std::uint16_t >(offset / 2);
}

// Pointers are word addresses here, and byte addresses as integers. See CDspTargetInfo.
std::optional< SConstant > CCodeGenerator::Evaluate(const llvm::Value* value) {
  if (const auto* integer = llvm::dyn_cast< llvm::ConstantInt >(value)) {
    return SConstant{integer->getValue().getBitWidth() <= 64 ? integer->getZExtValue() : 0};
  }

  if (llvm::isa< llvm::ConstantPointerNull >(value) || llvm::isa< llvm::UndefValue >(value)) {
    return SConstant{};
  }

  if (const auto* global = llvm::dyn_cast< llvm::GlobalVariable >(value)) {
    if (const auto port = FindPort(*global)) {
      return SConstant{*port};
    }

    if (FindRegister(*global) || (!mAllowsCode && (FindCode(*global) || FindTable(*global)))) {
      return std::nullopt; // not in data memory
    }

    return SConstant{0, SymbolOf(*global)};
  }

  if (llvm::isa< llvm::AllocaInst >(value)) {
    const SValue slot = Slot(value);
    return SConstant{slot.mNumber, slot.mSymbol};
  }

  if (const auto* function = llvm::dyn_cast< llvm::Function >(value)) {
    if (mAllowsCode && !FindInterrupt(*function)) {
      const auto rom = FindRom(*function);
      return rom ? SConstant{*rom} : SConstant{0, SymbolOf(*function)};
    }

    Fail(value, "pointers to functions are not supported");
    return SConstant{};
  }

  const auto* expression = llvm::dyn_cast< llvm::ConstantExpr >(value);
  if (!expression) {
    return std::nullopt;
  }

  const SConstant first = Evaluate(expression->getOperand(0)).value_or(SConstant{});
  const SConstant second =
      expression->getNumOperands() > 1 && !llvm::isa< llvm::GEPOperator >(value)
          ? Evaluate(expression->getOperand(1)).value_or(SConstant{})
          : SConstant{};
  switch (expression->getOpcode()) {
  case llvm::Instruction::GetElementPtr: {
    llvm::APInt offset(16, 0);
    if (!llvm::cast< llvm::GEPOperator >(expression)->accumulateConstantOffset(mLayout, offset)) {
      break;
    }

    return SConstant{(first.mNumber + WordOffset(value, offset)) & 0xffff, first.mSymbol};
  }
  case llvm::Instruction::PtrToInt:
  case llvm::Instruction::PtrToAddr:
    return SConstant{(first.mNumber << 1) & 0xffff, first.mSymbol, !first.IsNumber()};
  case llvm::Instruction::IntToPtr:
    if (!first.IsNumber() && (!first.mIsBytes || first.mNumber % 2 != 0)) {
      break;
    }

    return SConstant{static_cast< std::uint16_t >(static_cast< std::int16_t >(first.mNumber) >> 1),
                     first.mSymbol};
  case llvm::Instruction::Add:
    if (!first.IsNumber() && !second.IsNumber()) {
      break;
    }

    return SConstant{first.mNumber + second.mNumber,
                     first.IsNumber() ? second.mSymbol : first.mSymbol,
                     first.mIsBytes || second.mIsBytes};
  case llvm::Instruction::Sub:
    if (second.IsNumber()) {
      return SConstant{first.mNumber - second.mNumber, first.mSymbol, first.mIsBytes};
    }

    if (first.mSymbol != second.mSymbol || first.mIsBytes != second.mIsBytes) {
      break;
    }

    return SConstant{first.mNumber - second.mNumber};
  case llvm::Instruction::Xor:
    if (!first.IsNumber() || !second.IsNumber()) {
      break;
    }

    return SConstant{first.mNumber ^ second.mNumber};
  case llvm::Instruction::Trunc:
    if (!first.IsNumber() && Width(value) != 16) {
      break;
    }

    return first;
  default:
    break;
  }

  Fail(value, "unsupported constant");
  return SConstant{};
}

std::optional< std::uint64_t > CCodeGenerator::EvaluateNumber(const llvm::Value* value) {
  const auto constant = Evaluate(value);
  return constant && constant->IsNumber() ? std::optional(constant->mNumber) : std::nullopt;
}

void CCodeGenerator::Initialize(const llvm::Constant* constant, std::uint64_t offset,
                                SSection& section) {
  if (constant->isNullValue() || llvm::isa< llvm::UndefValue >(constant)) {
    return;
  }

  llvm::Type* type = constant->getType();
  if (const auto* array = llvm::dyn_cast< llvm::ArrayType >(type)) {
    const std::uint64_t stride = mLayout.getTypeAllocSize(array->getElementType());
    for (unsigned i = 0; i < array->getNumElements(); ++i) {
      Initialize(constant->getAggregateElement(i), offset + i * stride, section);
    }

    return;
  }

  if (auto* structure = llvm::dyn_cast< llvm::StructType >(type)) {
    const llvm::StructLayout* layout = mLayout.getStructLayout(structure);
    for (unsigned i = 0; i < structure->getNumElements(); ++i) {
      Initialize(constant->getAggregateElement(i), offset + layout->getElementOffset(i), section);
    }

    return;
  }

  if (!type->isIntegerTy() && !type->isPointerTy()) {
    Fail(constant, "unsupported initial value");
    return;
  }

  const SConstant value = Evaluate(constant).value_or(SConstant{});
  const std::uint64_t size = mLayout.getTypeStoreSize(type);
  if (!value.IsNumber()) {
    const std::uint64_t low = offset + size - 2;
    if (size < 2 || low % 2 != 0) {
      Fail(constant, "unsupported initial value");
      return;
    }

    CEmitter word;
    word.Value(value.Low());
    SRelocation relocation = word.Finish(0).mRelocations.front();
    relocation.mPosition = static_cast< std::uint32_t >(low / 2);
    section.mRelocations.push_back(relocation);
    return;
  }

  for (std::uint64_t i = 0; i < size && i < 8; ++i) {
    const std::uint64_t at = offset + size - 1 - i;
    section.mWords[at / 2] |=
        static_cast< std::uint16_t >((value.mNumber >> (i * 8) & 0xff) << (at % 2 == 0 ? 8 : 0));
  }
}

std::uint32_t CCodeGenerator::SymbolOf(const llvm::GlobalObject& global) {
  const auto [found, isNew] =
      mSymbols.emplace(&global, static_cast< std::uint32_t >(mObject.mSymbols.size()));
  if (isNew) {
    mObject.mSymbols.push_back(
        {.mName = global.getName().str(),
         .mType = llvm::isa< llvm::Function >(global) ? ESymbol::Function : ESymbol::Object,
         .mBinding = global.hasLocalLinkage()   ? EBinding::Local
                     : global.isWeakForLinker() ? EBinding::Weak
                                                : EBinding::Global});
  }

  return found->second;
}

std::uint32_t CCodeGenerator::FrameOf(const llvm::Function& function) {
  const auto [found, isNew] =
      mFrameSymbols.emplace(&function, static_cast< std::uint32_t >(mObject.mSymbols.size()));
  if (isNew) {
    SSymbol symbol = mObject.mSymbols[SymbolOf(function)];
    symbol.mName += ".frame";
    symbol.mType = ESymbol::Object;
    symbol.mSection = SSymbol::kUndefined;
    found->second = static_cast< std::uint32_t >(mObject.mSymbols.size());
    mObject.mSymbols.push_back(std::move(symbol));
  }

  return found->second;
}

std::uint32_t CCodeGenerator::AddSection(SSection section, const llvm::GlobalObject& global) {
  const auto index = static_cast< std::uint32_t >(mObject.mSections.size());
  SSymbol& symbol = mObject.mSymbols[SymbolOf(global)];
  symbol.mSection = index;
  section.mIsKept = section.IsCode() && mKept.contains(&global);
  symbol.mSize = section.mSize;
  mObject.mSections.push_back(std::move(section));
  return index;
}

void CCodeGenerator::EmitGlobal(const llvm::GlobalVariable& global) {
  if (global.getName().starts_with("llvm.")) {
    if (global.getName() == "llvm.global_ctors") {
      Fail(nullptr, "global variables with constructors are not supported");
    }

    return;
  }

  if (const auto number = FindRegister(global)) {
    mRegisters[&global] = static_cast< Register >(*number);
    return;
  }

  const std::uint64_t words = (mLayout.getTypeAllocSize(global.getValueType()) + 1) / 2;
  if (const auto port = FindPort(global)) {
    if (global.hasInitializer() && !global.getInitializer()->isNullValue()) {
      Fail(&global, "a port cannot have an initial value");
    }

    mObject.mSymbols.push_back({.mName = global.getName().str(),
                                .mType = ESymbol::Object,
                                .mBinding = EBinding::Local,
                                .mSection = SSymbol::kAbsolute,
                                .mAddress = *port,
                                .mSize = static_cast< std::uint32_t >(words)});
    return;
  }

  // Tables come with the functions, in the order of the source.
  if (global.isDeclaration() || global.hasAvailableExternallyLinkage() || FindTable(global)) {
    return;
  }

  if (words > kDataWords) {
    Fail(nullptr, "global variables do not fit in data memory");
    return;
  }

  const auto address = FindCode(global);
  const bool isZero = !address && global.getInitializer()->isNullValue();
  SSection section{.mKind = address  ? ESection::Fixed
                            : isZero ? ESection::Zero
                                     : ESection::Data,
                   .mName = global.getName().str(),
                   .mNumber = address.value_or(0),
                   .mSize = static_cast< std::uint32_t >(words)};
  if (!isZero) {
    section.mWords.resize(words);
    mAllowsCode = address.has_value();
    Initialize(global.getInitializer(), 0, section);
    mAllowsCode = false;
  }

  AddSection(std::move(section), global);
}

std::uint16_t CCodeGenerator::ReturnWords(const llvm::Function& function) {
  return function.getReturnType()->isVoidTy() ? 0 : 2;
}

// The return value and parameters are where callers expect them, see Object.hpp. Slot adds places
// for the values that really end up in memory.
void CCodeGenerator::PlaceFrame(const llvm::Function& function) {
  mFrame = {};
  mFrame.mSymbol = FrameOf(function);
  mFrame.mSize = ReturnWords(function);
  for (const llvm::Argument& argument : function.args()) {
    mFrame.mSlots[&argument] = static_cast< std::uint16_t >(mFrame.mSize);
    mFrame.mSize += Words(&argument);
  }

  if (FindInterrupt(function)) {
    mFrame.mSavedSlot = static_cast< std::uint16_t >(mFrame.mSize);
    mFrame.mSize += std::size(kSaved);
  }
}

SValue CCodeGenerator::Slot(const llvm::Value* value) {
  const auto [slot, isNew] =
      mFrame.mSlots.emplace(value, static_cast< std::uint16_t >(mFrame.mSize));
  if (isNew) {
    std::uint64_t words = 0;
    if (const auto* variable = llvm::dyn_cast< llvm::AllocaInst >(value)) {
      const auto bytes = variable->getAllocationSize(mLayout);
      if (!variable->isStaticAlloca() || !bytes) {
        Fail(variable, "arrays of variable size are not supported");
      } else {
        words = (bytes->getFixedValue() + 1) / 2;
      }
    } else if (llvm::isa< llvm::Instruction >(value)) {
      words = Words(value);
    } else {
      Fail(value, "unsupported value");
    }

    if (words > kDataWords || mFrame.mSize + words > kDataWords) {
      Fail(nullptr, "variables do not fit in data memory");
    } else {
      mFrame.mSize += static_cast< std::uint32_t >(words);
    }
  }

  return {mFrame.mSymbol, slot->second};
}

SValue CCodeGenerator::Temporary(const llvm::PHINode* phi) {
  const auto [slot, isNew] =
      mFrame.mTemporaries.emplace(phi, static_cast< std::uint16_t >(mFrame.mSize));
  if (isNew) {
    mFrame.mSize += Words(phi);
  }

  return {mFrame.mSymbol, slot->second};
}

SOperand CCodeGenerator::Operand(const llvm::Value* value, int word) {
  const int last = Words(value) - 1;
  if (const auto known = Evaluate(value)) {
    if (word == last) {
      return {true, known->Low()};
    }

    return {true, known->IsNumber() ? static_cast< std::uint16_t >(known->mNumber >> 16)
                                    : std::uint16_t{0}};
  }

  return {false, Slot(value) + word};
}

void CCodeGenerator::LoadWord(Register to, SOperand from) {
  if (from.mIsConstant) {
    mOut.LoadImmediate(to, from.mValue);
  } else {
    mOut.Load(to, from.mValue);
  }
}

void CCodeGenerator::CopyWords(SValue to, const llvm::Value* from) {
  for (int i = 0; i < Words(from); ++i) {
    LoadWord(Register::AX0H, Operand(from, i));
    mOut.Store(to + i, Register::AX0H);
  }
}

void CCodeGenerator::LoadRaw(int accumulator, const llvm::Value* value) {
  LoadWord(Register::AX0H, Operand(value, 0));
  mOut.MoveExtended(accumulator, Register::AX0H);
  if (Words(value) == 2) {
    LoadWord(kLow[accumulator], Operand(value, 1));
  }
}

void CCodeGenerator::LoadExtended(int accumulator, const llvm::Value* value, bool isSigned) {
  const int width = Width(value);
  const int unused = width > 16 ? 32 - width : 16 - width;
  if (isSigned) {
    LoadRaw(accumulator, value);
    if (unused != 0) {
      // Accumulators have 40 bits, 8 more than the largest value.
      mOut.Shift(accumulator, unused + 8, false);
      mOut.Shift(accumulator, -(unused + 8), true);
    }

    return;
  }

  mOut.Clear(accumulator);
  LoadWord(kMiddle[accumulator], Operand(value, 0));
  if (Words(value) == 2) {
    LoadWord(kLow[accumulator], Operand(value, 1));
  }

  if (unused != 0) {
    mOut.AndImmediate(accumulator, static_cast< std::uint16_t >(0xffff >> unused));
  }
}

void CCodeGenerator::StoreResult(const llvm::Value* value, int accumulator) {
  const SValue slot = Slot(value);
  mOut.Store(slot, kMiddle[accumulator]);
  if (Words(value) == 2) {
    mOut.Store(slot + 1, kLow[accumulator]);
  }
}

void CCodeGenerator::LoadAmount(const llvm::Value* amount) {
  if (Words(amount) == 2) {
    LoadWord(Register::AX0H, Operand(amount, 1));
    mOut.MoveExtended(1, Register::AX0H);
  } else {
    LoadExtended(1, amount, false);
  }
}

ECondition CCodeGenerator::EmitCompare(llvm::CmpInst::Predicate predicate, const llvm::Value* left,
                                       const llvm::Value* right) {
  // Equality can use either, and sign extension takes no instructions for whole words.
  const bool isSigned = llvm::CmpInst::isSigned(predicate) ||
                        (llvm::CmpInst::isEquality(predicate) && Width(left) % 16 == 0);
  LoadExtended(0, left, isSigned);
  LoadExtended(1, right, isSigned);
  mOut.Word(0x8200); // cmp
  // Extended values cannot overflow an accumulator, so signed conditions do for both kinds.
  switch (predicate) {
  case llvm::CmpInst::ICMP_EQ:
    return ECondition::Equal;
  case llvm::CmpInst::ICMP_NE:
    return ECondition::NotEqual;
  case llvm::CmpInst::ICMP_SLT:
  case llvm::CmpInst::ICMP_ULT:
    return ECondition::Less;
  case llvm::CmpInst::ICMP_SLE:
  case llvm::CmpInst::ICMP_ULE:
    return ECondition::LessEqual;
  case llvm::CmpInst::ICMP_SGT:
  case llvm::CmpInst::ICMP_UGT:
    return ECondition::Greater;
  default:
    return ECondition::GreaterEqual;
  }
}

ECondition CCodeGenerator::EmitCondition(const llvm::Value* condition) {
  LoadRaw(0, condition);
  mOut.AndImmediate(0, 1);
  return ECondition::NotEqual;
}

// A block that only leaves for a function that does not return. Jumps go straight there.
const llvm::Function* FindExit(const llvm::BasicBlock* block) {
  const auto* call = llvm::dyn_cast< llvm::CallInst >(&block->front());
  if (!call || call->arg_size() != 0) {
    return nullptr;
  }

  const bool isTailCall = call->isMustTailCall() && call->getType()->isVoidTy();
  if (!isTailCall &&
      !(call->doesNotReturn() && llvm::isa< llvm::UnreachableInst >(call->getNextNode()))) {
    return nullptr;
  }

  const llvm::Function* callee = call->getCalledFunction();
  return callee && !callee->isIntrinsic() && !FindInstruction(*callee) && !FindLoader(*callee) &&
                 !IsWord(*callee) && !IsEndLoop(*callee)
             ? callee
             : nullptr;
}

bool IsEmpty(const llvm::BasicBlock* block) {
  const auto* jump = llvm::dyn_cast< llvm::UncondBrInst >(&block->front());
  return jump && jump->getSuccessor(0) != block && jump->getSuccessor(0)->phis().empty();
}

// Nothing falls into these blocks, and jumps skip them.
bool IsLeftOut(const llvm::BasicBlock* block) {
  if (block == &block->getParent()->front()) {
    return false;
  }

  if (!FindExit(block)) {
    return IsEmpty(block);
  }

  // Jumps that take the place of a return stay where the source has them, unless only branches lead
  // to them.
  const auto isBranch = [](const llvm::BasicBlock* from) {
    return llvm::isa< llvm::CondBrInst >(from->getTerminator());
  };
  return !llvm::cast< llvm::CallInst >(block->front()).isMustTailCall() ||
         llvm::all_of(llvm::predecessors(block), isBranch);
}

bool CCodeGenerator::NeedsCopies(const llvm::BasicBlock* to) { return !to->phis().empty(); }

const llvm::BasicBlock* CCodeGenerator::Destination(const llvm::BasicBlock* block) {
  for (int i = 0; i < 8 && IsEmpty(block); ++i) {
    block = llvm::cast< llvm::UncondBrInst >(block->front()).getSuccessor(0);
  }

  return block;
}

void CCodeGenerator::EmitCallTo(const llvm::Function& callee, bool isJump, ECondition condition) {
  if (FindInterrupt(callee)) {
    Fail(nullptr, "interrupt handlers cannot be called: " + callee.getName());
  }

  const auto rom = FindRom(callee);
  const SValue address = rom ? SValue(*rom) : SValue(SymbolOf(callee), 0);
  isJump ? mOut.Jump(address, condition) : mOut.Call(address);
}

void CCodeGenerator::EmitJump(const llvm::BasicBlock* to, ECondition condition) {
  to = Destination(to);
  const llvm::Function* exit = FindExit(to);
  if (exit && (condition != ECondition::Always || IsLeftOut(to))) {
    EmitCallTo(*exit, true, condition);
    const bool isTail = llvm::cast< llvm::CallInst >(to->front()).isMustTailCall();
    (isTail ? mTailEnd : mExitEnd) = mOut.Address();
  } else if (condition != ECondition::Always || to != mNextBlock) {
    mOut.Jump(mBlocks.at(to), condition);
  }
}

// Gives the phis of a block their values. They change all at once, so with several of them the new
// values are collected first.
void CCodeGenerator::EmitEdge(const llvm::BasicBlock* from, const llvm::BasicBlock* to) {
  std::vector< const llvm::PHINode* > phis;
  for (const llvm::PHINode& phi : to->phis()) {
    phis.push_back(&phi);
  }

  if (phis.size() == 1) {
    CopyWords(Slot(phis[0]), phis[0]->getIncomingValueForBlock(from));
  } else {
    for (const llvm::PHINode* phi : phis) {
      CopyWords(Temporary(phi), phi->getIncomingValueForBlock(from));
    }

    for (const llvm::PHINode* phi : phis) {
      for (int i = 0; i < Words(phi); ++i) {
        mOut.Load(Register::AX0H, Temporary(phi) + i);
        mOut.Store(Slot(phi) + i, Register::AX0H);
      }
    }
  }

  EmitJump(to);
}

bool IsPartOfBranch(const llvm::ICmpInst& compare) {
  return compare.hasOneUse() && llvm::isa< llvm::CondBrInst >(compare.user_back()) &&
         compare.user_back()->getParent() == compare.getParent();
}

void CCodeGenerator::EmitBranch(const llvm::CondBrInst& branch) {
  ECondition condition{};
  const auto* compare = llvm::dyn_cast< llvm::ICmpInst >(branch.getCondition());
  if (const auto direct = EmitDirectTest(branch.getCondition())) {
    condition = *direct;
  } else if (compare && IsPartOfBranch(*compare)) {
    condition =
        EmitCompare(compare->getPredicate(), compare->getOperand(0), compare->getOperand(1));
  } else {
    condition = EmitCondition(branch.getCondition());
  }

  const llvm::BasicBlock* from = branch.getParent();
  const llvm::BasicBlock* taken = branch.getSuccessor(0);
  const llvm::BasicBlock* other = branch.getSuccessor(1);
  // The conditional jump goes to a block that needs no copies, and best not to the next one.
  if (NeedsCopies(taken) || (Destination(taken) == mNextBlock && !NeedsCopies(other))) {
    std::swap(taken, other);
    condition = Opposite(condition);
  }

  if (!NeedsCopies(taken)) {
    EmitJump(taken, condition);
    EmitEdge(from, other);
    return;
  }

  const CEmitter::Label edge = mOut.NewLabel();
  mOut.Jump(edge, condition);
  const llvm::BasicBlock* next = std::exchange(mNextBlock, nullptr);
  EmitEdge(from, other);
  mNextBlock = next;
  mOut.Bind(edge);
  EmitEdge(from, taken);
}

std::optional< Register > CCodeGenerator::RegisterOf(const llvm::Value* pointer) {
  const auto found = mRegisters.find(pointer);
  return found == mRegisters.end() ? std::nullopt : std::optional(found->second);
}

// Whether nothing that could change a register or port comes between two instructions of a block.
bool AreAdjacent(const llvm::Instruction* first, const llvm::Instruction* second) {
  if (first->getParent() != second->getParent()) {
    return false;
  }

  for (const auto* i = first->getNextNode(); i && i != second; i = i->getNextNode()) {
    if (i->mayHaveSideEffects() || i->mayReadFromMemory()) {
      return false;
    }
  }

  return true;
}

// The register that a value was loaded from, if the value is only used directly.
std::optional< Register > CCodeGenerator::DirectRegister(const llvm::Value* value) {
  const auto* load = llvm::dyn_cast< llvm::LoadInst >(value);
  return load && IsUsedDirectly(*load) ? RegisterOf(load->getPointerOperand()) : std::nullopt;
}

struct SImmediate {
  std::uint16_t mOpcode;
  std::uint16_t mValue;
};

// Operations on the middle part of an accumulator with a constant.
std::optional< SImmediate > FindImmediate(const llvm::BinaryOperator& operation) {
  const auto* constant = llvm::dyn_cast< llvm::ConstantInt >(operation.getOperand(1));
  if (!constant || constant->getBitWidth() != 16) {
    return std::nullopt;
  }

  const auto value = static_cast< std::uint16_t >(constant->getZExtValue());
  switch (operation.getOpcode()) {
  case llvm::Instruction::Xor:
    return SImmediate{0x0220, value};
  case llvm::Instruction::And:
    return SImmediate{0x0240, value};
  case llvm::Instruction::Or:
    return SImmediate{0x0260, value};
  default:
    return std::nullopt;
  }
}

int MiddleOf(Register reg) { return reg == Register::AC0M ? 0 : reg == Register::AC1M ? 1 : -1; }

// Tests of one bit in the middle part of an accumulator. Returns the bit, and if one means true.
std::optional< std::pair< std::uint16_t, bool > > FindBitTest(const llvm::ICmpInst& compare) {
  const auto* constant = llvm::dyn_cast< llvm::ConstantInt >(compare.getOperand(1));
  if (!constant || constant->getBitWidth() != 16) {
    return std::nullopt;
  }

  if (compare.getPredicate() == llvm::CmpInst::ICMP_SGT && constant->isMinusOne()) {
    return std::pair{std::uint16_t{0x8000}, false};
  }

  if (compare.getPredicate() == llvm::CmpInst::ICMP_SLT && constant->isZero()) {
    return std::pair{std::uint16_t{0x8000}, true};
  }

  const auto* mask = llvm::dyn_cast< llvm::BinaryOperator >(compare.getOperand(0));
  if (!compare.isEquality() || !constant->isZero() || !mask || !mask->hasOneUse() ||
      mask->getOpcode() != llvm::Instruction::And) {
    return std::nullopt;
  }

  const auto* bit = llvm::dyn_cast< llvm::ConstantInt >(mask->getOperand(1));
  if (!bit || !bit->getValue().isPowerOf2()) {
    return std::nullopt;
  }

  return std::pair{static_cast< std::uint16_t >(bit->getZExtValue()),
                   compare.getPredicate() == llvm::CmpInst::ICMP_NE};
}

bool CCodeGenerator::IsUsedDirectly(const llvm::LoadInst& load) {
  const auto source = RegisterOf(load.getPointerOperand());
  if (!load.hasOneUse()) {
    return false;
  }

  const llvm::Instruction* user = load.user_back();
  if (const auto* store = llvm::dyn_cast< llvm::StoreInst >(user)) {
    const auto target = RegisterOf(store->getPointerOperand());
    return AreAdjacent(&load, store) && Width(&load) == 16 && store->getValueOperand() == &load &&
           ((source && Evaluate(store->getPointerOperand())) || (source && target) ||
            (target && Evaluate(load.getPointerOperand())));
  }

  if (!source) {
    return false;
  }

  if (const auto* operation = llvm::dyn_cast< llvm::BinaryOperator >(user)) {
    if (MiddleOf(*source) < 0 || !operation->hasOneUse() || operation->getOperand(0) != &load) {
      return false;
    }

    const auto* next = operation->user_back();
    if (const auto* store = llvm::dyn_cast< llvm::StoreInst >(next)) {
      return FindImmediate(*operation) && store->getValueOperand() == operation &&
             RegisterOf(store->getPointerOperand()) == source && AreAdjacent(&load, store);
    }

    const auto* compare = llvm::dyn_cast< llvm::ICmpInst >(next);
    return compare && FindBitTest(*compare) && IsPartOfBranch(*compare) &&
           AreAdjacent(&load, compare->user_back());
  }

  const auto* compare = llvm::dyn_cast< llvm::ICmpInst >(user);
  if (!compare || compare->getOperand(0) != &load || !IsPartOfBranch(*compare) ||
      !AreAdjacent(&load, compare->user_back())) {
    return false;
  }

  if (Width(&load) == 32) { // cmpi compares all of an accumulator
    const auto* constant = llvm::dyn_cast< llvm::ConstantInt >(compare->getOperand(1));
    return constant && (constant->getZExtValue() & 0xffff) == 0 && compare->isEquality();
  }

  return MiddleOf(*source) >= 0 && FindBitTest(*compare);
}

bool CCodeGenerator::EmitDirectStore(const llvm::StoreInst& store) {
  const llvm::Value* value = store.getValueOperand();
  const auto target = RegisterOf(store.getPointerOperand());
  const auto port = target ? std::nullopt : Evaluate(store.getPointerOperand());
  if (Width(value) == 16) {
    if (const auto* load = llvm::dyn_cast< llvm::LoadInst >(value); load && IsUsedDirectly(*load)) {
      const auto source = RegisterOf(load->getPointerOperand());
      if (source && target) {
        mOut.Move(*target, *source);
      } else if (target) {
        mOut.LoadPort(*target, Evaluate(load->getPointerOperand())->Low());
      } else {
        mOut.StorePort(port->Low(), *source);
      }

      return true;
    }

    if (const auto constant = Evaluate(value); constant && port && port->IsPort()) {
      mOut.StorePortImmediate(static_cast< std::uint16_t >(port->mNumber), constant->Low());
      return true;
    }

    if (const auto* operation = llvm::dyn_cast< llvm::BinaryOperator >(value);
        operation && target && DirectRegister(operation->getOperand(0)) == target) {
      const SImmediate immediate = *FindImmediate(*operation);
      mOut.Word(immediate.mOpcode | MiddleOf(*target) << 8);
      mOut.Word(immediate.mValue);
      return true;
    }
  }

  if (!target) {
    return false;
  }

  if (Width(value) == 32) {
    const int accumulator = *target == Register::ACC1;
    LoadWord(kMiddle[accumulator], Operand(value, 0));
    LoadWord(kLow[accumulator], Operand(value, 1));
  } else {
    LoadWord(*target, Operand(value, 0));
  }

  return true;
}

// Tests a register without copying it, if the branch on the condition allows that.
std::optional< ECondition > CCodeGenerator::EmitDirectTest(const llvm::Value* condition) {
  if (const auto* call = llvm::dyn_cast< llvm::CallInst >(condition)) {
    const llvm::Function* callee = call->getCalledFunction();
    const auto number = callee ? FindCondition(*callee) : std::nullopt;
    return number ? std::optional(static_cast< ECondition >(*number)) : std::nullopt;
  }

  const auto* compare = llvm::dyn_cast< llvm::ICmpInst >(condition);
  if (!compare) {
    return std::nullopt;
  }

  if (const auto test = FindBitTest(*compare)) {
    const auto* mask = llvm::dyn_cast< llvm::BinaryOperator >(compare->getOperand(0));
    const auto source = DirectRegister(mask ? mask->getOperand(0) : compare->getOperand(0));
    if (source) {
      mOut.Word(0x02c0 | MiddleOf(*source) << 8); // andcf: logic zero if all the bits are ones
      mOut.Word(test->first);
      return test->second ? ECondition::LogicZero : ECondition::NotLogicZero;
    }

    return std::nullopt;
  }

  const auto source = DirectRegister(compare->getOperand(0));
  if (!source) {
    return std::nullopt;
  }

  mOut.Word(0x0280 | (*source == Register::ACC1) << 8); // cmpi
  mOut.Word(static_cast< std::uint16_t >(*EvaluateNumber(compare->getOperand(1)) >> 16));
  return compare->getPredicate() == llvm::CmpInst::ICMP_EQ ? ECondition::Equal
                                                           : ECondition::NotEqual;
}

// Whether an instruction is part of another one that uses it.
bool IsFolded(const llvm::Instruction& instruction,
              llvm::function_ref< bool(const llvm::LoadInst&) > isDirect) {
  const auto* load = llvm::dyn_cast< llvm::LoadInst >(&instruction);
  if (const auto* operation = llvm::dyn_cast< llvm::BinaryOperator >(&instruction)) {
    load = llvm::dyn_cast< llvm::LoadInst >(operation->getOperand(0));
  }

  return load && isDirect(*load);
}

void CCodeGenerator::EmitSelect(const llvm::Value* result, ECondition condition,
                                const llvm::Value* whenTrue, const llvm::Value* whenFalse) {
  const CEmitter::Label isTrue = mOut.NewLabel();
  const CEmitter::Label end = mOut.NewLabel();
  mOut.Jump(isTrue, condition);
  CopyWords(Slot(result), whenFalse);
  mOut.Jump(end);
  mOut.Bind(isTrue);
  CopyWords(Slot(result), whenTrue);
  mOut.Bind(end);
}

void CCodeGenerator::EmitShift(const llvm::Value* result, unsigned opcode, const llvm::Value* value,
                               const llvm::Value* amount) {
  const bool isLeft = opcode == llvm::Instruction::Shl;
  const bool isArithmetic = opcode == llvm::Instruction::AShr;
  if (isLeft) {
    LoadRaw(0, value);
  } else {
    LoadExtended(0, value, isArithmetic);
  }

  if (const auto known = EvaluateNumber(amount)) {
    const int bits = static_cast< int >(*known & 0x1f);
    mOut.Shift(0, isLeft ? bits : -bits, isArithmetic);
  } else {
    LoadAmount(amount);
    if (isLeft) {
      mOut.Word(0x7d00); // neg $ACC1
    }

    mOut.Word(isArithmetic ? 0x02cb : 0x02ca); // asrn or lsrn
  }

  StoreResult(result, 0);
}

// The startup code selects products that are not doubled, and unsigned low parts for mulx.
void CCodeGenerator::EmitMultiply(const llvm::BinaryOperator& operation) {
  const llvm::Value* left = operation.getOperand(0);
  const llvm::Value* right = operation.getOperand(1);
  if (Words(&operation) == 1) {
    LoadWord(Register::AX0H, Operand(left, 0));
    LoadWord(Register::AX1H, Operand(right, 0));
    mOut.Word(0xb800); // mulx $AX0.H, $AX1.H
    mOut.Word(0x6e00); // movp $ACC0
    mOut.Store(Slot(&operation), Register::AC0L);
    return;
  }

  LoadWord(Register::AX0H, Operand(left, 0));
  LoadWord(Register::AX0L, Operand(left, 1));
  LoadWord(Register::AX1H, Operand(right, 0));
  LoadWord(Register::AX1L, Operand(right, 1));
  mOut.Word(0xa000);                                     // mulx $AX0.L, $AX1.L
  mOut.Word(0x6e00);                                     // movp $ACC0
  for (const std::uint16_t product : {0xb000, 0xa800}) { // high with low, low with high
    mOut.Word(product);
    mOut.Word(0x6f00); // movp $ACC1
    mOut.Shift(1, 16, false);
    mOut.Word(0x4c00); // add $ACC0, $ACC1
  }

  StoreResult(&operation, 0);
}

void CCodeGenerator::EmitBinary(const llvm::BinaryOperator& operation) {
  const llvm::Value* left = operation.getOperand(0);
  const llvm::Value* right = operation.getOperand(1);
  switch (operation.getOpcode()) {
  case llvm::Instruction::Add:
  case llvm::Instruction::Sub:
    LoadRaw(0, left);
    LoadRaw(1, right);
    mOut.Word(operation.getOpcode() == llvm::Instruction::Add ? 0x4c00 : 0x5c00);
    StoreResult(&operation, 0);
    return;
  case llvm::Instruction::Mul:
    EmitMultiply(operation);
    return;
  case llvm::Instruction::Shl:
  case llvm::Instruction::LShr:
  case llvm::Instruction::AShr:
    EmitShift(&operation, operation.getOpcode(), left, right);
    return;
  case llvm::Instruction::And:
  case llvm::Instruction::Or:
  case llvm::Instruction::Xor: {
    const std::uint16_t opcode = operation.getOpcode() == llvm::Instruction::And  ? 0x3400
                                 : operation.getOpcode() == llvm::Instruction::Or ? 0x3800
                                                                                  : 0x3000;
    for (int i = 0; i < Words(&operation); ++i) {
      LoadWord(Register::AC0M, Operand(left, i));
      LoadWord(Register::AX0H, Operand(right, i));
      mOut.Word(opcode);
      mOut.Store(Slot(&operation) + i, Register::AC0M);
    }

    return;
  }
  default:
    Fail(&operation, "unsupported operation");
  }
}

void CCodeGenerator::EmitCast(const llvm::CastInst& cast) {
  const llvm::Value* source = cast.getOperand(0);
  switch (cast.getOpcode()) {
  case llvm::Instruction::Trunc:
    for (int i = 0; i < Words(&cast); ++i) {
      LoadWord(Register::AX0H, Operand(source, Words(source) - Words(&cast) + i));
      mOut.Store(Slot(&cast) + i, Register::AX0H);
    }

    return;
  case llvm::Instruction::ZExt:
  case llvm::Instruction::SExt: {
    const bool isSigned = cast.getOpcode() == llvm::Instruction::SExt;
    LoadExtended(0, source, isSigned);
    if (Words(&cast) > Words(source)) {
      mOut.Shift(0, -16, isSigned);
    }

    StoreResult(&cast, 0);
    return;
  }
  case llvm::Instruction::PtrToInt:
  case llvm::Instruction::PtrToAddr:
  case llvm::Instruction::IntToPtr:
    if (Width(source) != 16 || Width(&cast) != 16) {
      Fail(&cast, "pointers only convert to and from 16-bit integers");
    }

    LoadRaw(0, source);
    mOut.Shift(0, cast.getOpcode() == llvm::Instruction::IntToPtr ? -1 : 1, true);
    StoreResult(&cast, 0);
    return;
  default:
    Fail(&cast, "unsupported conversion");
  }
}

void CCodeGenerator::EmitAddress(const llvm::GetElementPtrInst& address) {
  llvm::SmallMapVector< llvm::Value*, llvm::APInt, 4 > variable;
  llvm::APInt constant(16, 0);
  if (!llvm::cast< llvm::GEPOperator >(address).collectOffset(mLayout, 16, variable, constant)) {
    Fail(&address, "unsupported address");
    return;
  }

  // LLVM can count in bytes. The index is then halved here, if it is certain to be even.
  for (const auto& [index, scale] : variable) {
    if (scale[0] && llvm::computeKnownBits(index, mLayout).countMinTrailingZeros() == 0) {
      Fail(&address, "the DSP cannot address single bytes");
      return;
    }
  }

  LoadRaw(0, address.getPointerOperand());
  if (const std::uint16_t offset = WordOffset(&address, constant); offset != 0) {
    mOut.AddImmediate(0, offset);
  }

  for (const auto& [index, scale] : variable) {
    const auto factor =
        static_cast< std::uint16_t >(scale[0] ? scale.getZExtValue() : WordOffset(&address, scale));
    if (Words(index) == 2) {
      LoadWord(Register::AX0H, Operand(index, 1));
      mOut.MoveExtended(1, Register::AX0H);
    } else {
      LoadExtended(1, index, true);
    }

    if (scale[0]) {
      mOut.Shift(1, -1, true);
    }

    if (llvm::isPowerOf2_32(factor)) {
      mOut.Shift(1, static_cast< int >(llvm::Log2_32(factor)), false);
    } else {
      mOut.Word(0x1f40 | static_cast< std::uint16_t >(Register::AC1M)); // mrr $AX0.H, $AC1.M
      mOut.LoadImmediate(Register::AX1H, factor);
      mOut.Word(0xb800); // mulx $AX0.H, $AX1.H
      mOut.Word(0x6f00); // movp $ACC1
      mOut.Shift(1, 16, false);
    }

    mOut.Word(0x4c00); // add $ACC0, $ACC1
  }

  StoreResult(&address, 0);
}

void CCodeGenerator::EmitMemory(const llvm::Value* where, const llvm::Value* pointer,
                                const llvm::Value* value, bool isStore) {
  if (Width(value) <= 8) {
    Fail(where, "the DSP cannot access single bytes");
    return;
  }

  const auto address = Evaluate(pointer);
  if (!address) {
    mOut.Load(Register::AR0, Slot(pointer));
  }

  const int words = Words(value);
  for (int i = 0; i < words; ++i) {
    const SValue at = address.value_or(SConstant{}).Low() + i;
    const bool increment = i + 1 < words;
    if (isStore) {
      LoadWord(Register::AX0H, Operand(value, i));
      if (address) {
        mOut.Store(at, Register::AX0H);
      } else {
        mOut.StoreIndirect(Register::AR0, Register::AX0H, increment);
      }
    } else {
      if (address) {
        mOut.LoadVolatile(Register::AX0H, at);
      } else {
        mOut.LoadIndirect(Register::AX0H, Register::AR0, increment);
      }

      mOut.Store(Slot(value) + i, Register::AX0H);
    }
  }
}

void CCodeGenerator::EmitBlockCopy(const llvm::MemIntrinsic& copy) {
  const auto* fill = llvm::dyn_cast< llvm::MemSetInst >(&copy);
  if (const auto size = EvaluateNumber(copy.getLength()); size && *size % 2 != 0) {
    Fail(&copy, "the DSP cannot access single bytes");
    return;
  }

  if (const auto* move = llvm::dyn_cast< llvm::MemMoveInst >(&copy)) { // the SDK has a function
    llvm::Type* pointer = llvm::PointerType::get(mModule.getContext(), 0);
    llvm::Type* word = llvm::Type::getInt16Ty(mModule.getContext());
    auto callee = mModule.getOrInsertFunction("memmove", pointer, pointer, pointer, word);
    const auto& function = *llvm::cast< llvm::Function >(callee.getCallee());
    const SValue frame = SValue(FrameOf(function), 0) + ReturnWords(function);
    const SOperand arguments[] = {Operand(move->getDest(), 0), Operand(move->getSource(), 0),
                                  Operand(move->getLength(), Words(move->getLength()) - 1)};
    for (int i = 0; const SOperand& argument : arguments) {
      LoadWord(Register::AX0H, argument);
      mOut.Store(frame + i++, Register::AX0H);
    }

    EmitCallTo(function, false, ECondition::Always);
    return;
  }

  LoadAmount(copy.getLength());
  mOut.Shift(1, -1, false);
  LoadWord(Register::AR1, Operand(copy.getDest(), 0));
  if (fill) {
    const auto value = EvaluateNumber(fill->getValue());
    if (!value) {
      Fail(&copy, "the DSP cannot access single bytes");
      return;
    }

    mOut.LoadImmediate(Register::AX0H, static_cast< std::uint16_t >((*value & 0xff) * 0x101));
  } else {
    const auto& transfer = llvm::cast< llvm::MemTransferInst >(copy);
    LoadWord(Register::AR0, Operand(transfer.getSource(), 0));
  }

  const CEmitter::Label last = mOut.NewLabel();
  mOut.Word(0x0060 | static_cast< std::uint16_t >(Register::AC1M)); // bloop $AC1.M
  mOut.AddressOf(last);
  if (fill) {
    mOut.Word(0x0000);
  } else {
    mOut.LoadIndirect(Register::AX0H, Register::AR0, true);
  }

  mOut.Bind(last);
  mOut.StoreIndirect(Register::AR1, Register::AX0H, true);
}

void CCodeGenerator::EmitIntrinsic(const llvm::IntrinsicInst& call) {
  if (const auto* copy = llvm::dyn_cast< llvm::MemIntrinsic >(&call)) {
    EmitBlockCopy(*copy);
    return;
  }

  const auto minimum = [&](llvm::CmpInst::Predicate predicate) {
    const llvm::Value* left = call.getArgOperand(0);
    const llvm::Value* right = call.getArgOperand(1);
    EmitSelect(&call, EmitCompare(predicate, left, right), left, right);
  };

  switch (call.getIntrinsicID()) {
  case llvm::Intrinsic::lifetime_start:
  case llvm::Intrinsic::lifetime_end:
  case llvm::Intrinsic::assume:
  case llvm::Intrinsic::experimental_noalias_scope_decl:
    return;
  case llvm::Intrinsic::smin:
    minimum(llvm::CmpInst::ICMP_SLT);
    return;
  case llvm::Intrinsic::smax:
    minimum(llvm::CmpInst::ICMP_SGT);
    return;
  case llvm::Intrinsic::umin:
    minimum(llvm::CmpInst::ICMP_ULT);
    return;
  case llvm::Intrinsic::umax:
    minimum(llvm::CmpInst::ICMP_UGT);
    return;
  case llvm::Intrinsic::abs: {
    const CEmitter::Label end = mOut.NewLabel();
    LoadExtended(0, call.getArgOperand(0), true);
    mOut.Clear(1);
    mOut.Word(0x8200); // cmp
    mOut.Jump(end, ECondition::GreaterEqual);
    mOut.Word(0x7c00); // neg $ACC0
    mOut.Bind(end);
    StoreResult(&call, 0);
    return;
  }
  case llvm::Intrinsic::usub_sat: {
    const CEmitter::Label end = mOut.NewLabel();
    LoadExtended(0, call.getArgOperand(0), false);
    LoadExtended(1, call.getArgOperand(1), false);
    mOut.Word(0x5c00); // sub $ACC0, $ACC1
    mOut.Jump(end, ECondition::GreaterEqual);
    mOut.Clear(0);
    mOut.Bind(end);
    StoreResult(&call, 0);
    return;
  }
  case llvm::Intrinsic::fshl:
  case llvm::Intrinsic::fshr: {
    if (Width(&call) != 16) {
      break;
    }

    const bool isLeft = call.getIntrinsicID() == llvm::Intrinsic::fshl;
    LoadAmount(call.getArgOperand(2));
    mOut.AndImmediate(1, 15);
    if (isLeft) {
      mOut.Word(0x7d00); // neg $ACC1
    }

    LoadRaw(0, call.getArgOperand(0));
    LoadWord(Register::AC0L, Operand(call.getArgOperand(1), 0));
    mOut.Word(0x02ca); // lsrn
    mOut.Store(Slot(&call), isLeft ? Register::AC0M : Register::AC0L);
    return;
  }
  case llvm::Intrinsic::ctlz: {
    // Shifts the value up from the top of 32 bits until a one is there.
    const int width = Width(&call);
    const CEmitter::Label next = mOut.NewLabel();
    const CEmitter::Label end = mOut.NewLabel();
    LoadExtended(0, call.getArgOperand(0), false);
    mOut.Shift(0, width > 16 ? 32 - width : 16 - width, false);
    mOut.Clear(1);
    mOut.Bind(next);
    mOut.Word(0x02c0); // andcf $AC0.M, #0x8000
    mOut.Word(0x8000);
    mOut.Jump(end, ECondition::LogicZero);
    mOut.Shift(0, 1, false);
    mOut.AddImmediate(1, 1);
    mOut.Word(0x0380); // cmpi $AC1.M, #width
    mOut.Word(static_cast< std::uint16_t >(width));
    mOut.Jump(next, ECondition::NotEqual);
    mOut.Bind(end);
    if (Words(&call) == 2) {
      mOut.Shift(1, -16, false);
    }

    StoreResult(&call, 1);
    return;
  }
  default:
    break;
  }

  Fail(&call, "unsupported function");
}

// Calls of functions with attributes that stand for instructions. Returns false for others.
bool CCodeGenerator::EmitInstruction(const llvm::CallInst& call, const llvm::Function& callee) {
  if (const auto word = FindInstruction(callee)) {
    mOut.Word(*word);
    return true;
  }

  if (FindCondition(callee)) {
    // The branch emits it, right after what sets the condition.
    if (!call.hasOneUse() || !llvm::isa< llvm::CondBrInst >(call.user_back()) ||
        !AreAdjacent(&call, call.user_back())) {
      Fail(&call, "conditions can only be tested directly by if, and not at -O0");
    }

    return true;
  }

  if (const auto loader = FindLoader(callee)) {
    // The ROM comes back through $AR0.
    const CEmitter::Label back = mOut.NewLabel();
    mOut.Word(0x0080); // lri $AR0
    mOut.AddressOf(back);
    mOut.Jump(SValue(*loader));
    mOut.Bind(back);
    return true;
  }

  // Loop instructions have the address of their last instruction, so the end fills it in.
  if (IsEndLoop(callee)) {
    if (mLoops.empty() || mLoops.back().second == mOut.Address()) {
      Fail(&call, "there is no loop to end, or nothing in it");
      return true;
    }

    mOut.BindToLast(mLoops.back().first, mLoops.back().second);
    mLoops.pop_back();
    return true;
  }

  // The arguments are the words. The second one may be an address, which the linker knows.
  if (IsWord(callee) || IsLoop(callee)) {
    mAllowsCode = true;
    for (const llvm::Use& argument : call.args()) {
      const auto value = Evaluate(argument);
      if (!value) {
        Fail(&call, "instructions need constant operands, and at least -O1");
        break;
      }

      mOut.Value(value->Low());
    }

    mAllowsCode = false;
    if (IsLoop(callee)) {
      const CEmitter::Label last = mOut.NewLabel();
      mOut.AddressOf(last);
      mLoops.emplace_back(last, mOut.Address());
    }

    return true;
  }

  return false;
}

void CCodeGenerator::EmitCall(const llvm::CallInst& call) {
  if (const auto* intrinsic = llvm::dyn_cast< llvm::IntrinsicInst >(&call)) {
    EmitIntrinsic(*intrinsic);
    return;
  }

  // Without text, it only keeps LLVM from moving or joining code.
  if (const auto* assembly = llvm::dyn_cast< llvm::InlineAsm >(call.getCalledOperand())) {
    if (!assembly->getAsmString().empty() || call.arg_size() != 0 || !call.getType()->isVoidTy()) {
      Fail(&call, "inline assembly is not supported; Dsp/Instructions.h has every instruction");
    }

    return;
  }

  const llvm::Function* callee = call.getCalledFunction();
  if (!callee || callee->isVarArg()) {
    Fail(&call, "unsupported call");
    return;
  }

  if (EmitInstruction(call, *callee)) {
    return;
  }

  if (FindRom(*callee) && call.arg_size() != 0) {
    Fail(&call, "functions in the ROM cannot have parameters");
    return;
  }

  // The frame of a declared function starts as that of its definition, wherever that is.
  int next = ReturnWords(*callee);
  for (const llvm::Use& argument : call.args()) {
    CopyWords(SValue(FrameOf(*callee), 0) + next, argument);
    next += Words(argument);
  }

  // The return after it is left out, because the function that is jumped to returns.
  if (call.isMustTailCall() && (!call.getType()->isVoidTy() || FindInterrupt(*mFunction))) {
    Fail(&call, "only functions without result can end with a jump");
    return;
  }

  EmitCallTo(*callee, call.doesNotReturn() || call.isMustTailCall(), ECondition::Always);
  if (call.isMustTailCall()) {
    mTailEnd = mOut.Address();
    return;
  }

  if (!call.getType()->isVoidTy() && !call.doesNotReturn()) {
    const int first = ReturnWords(*callee) - Words(&call);
    for (int i = 0; i < Words(&call); ++i) {
      mOut.Load(Register::AX0H, SValue(FrameOf(*callee), 0) + first + i);
      mOut.Store(Slot(&call) + i, Register::AX0H);
    }
  }
}

void CCodeGenerator::EmitSwitch(const llvm::SwitchInst& branch) {
  std::vector< std::pair< CEmitter::Label, const llvm::BasicBlock* > > edges;
  for (const auto& option : branch.cases()) {
    const CEmitter::Label edge = mOut.NewLabel();
    mOut.Jump(edge,
              EmitCompare(llvm::CmpInst::ICMP_EQ, branch.getCondition(), option.getCaseValue()));
    edges.emplace_back(edge, option.getCaseSuccessor());
  }

  // The jumps for the cases come after this one, so it cannot be left out.
  const llvm::BasicBlock* next = std::exchange(mNextBlock, nullptr);
  EmitEdge(branch.getParent(), branch.getDefaultDest());
  for (const auto& [edge, target] : edges) {
    mOut.Bind(edge);
    EmitEdge(branch.getParent(), target);
  }

  mNextBlock = next;
}

void CCodeGenerator::Emit(const llvm::Instruction& instruction) {
  if (IsFolded(instruction, [this](const llvm::LoadInst& load) { return IsUsedDirectly(load); })) {
    return;
  }

  if (const auto* operation = llvm::dyn_cast< llvm::BinaryOperator >(&instruction)) {
    EmitBinary(*operation);
  } else if (const auto* cast = llvm::dyn_cast< llvm::CastInst >(&instruction)) {
    EmitCast(*cast);
  } else if (const auto* address = llvm::dyn_cast< llvm::GetElementPtrInst >(&instruction)) {
    EmitAddress(*address);
  } else if (const auto* load = llvm::dyn_cast< llvm::LoadInst >(&instruction)) {
    if (const auto source = RegisterOf(load->getPointerOperand()); source && Width(load) == 32) {
      StoreResult(load, *source == Register::ACC1);
    } else if (source) {
      mOut.Store(Slot(load), *source);
    } else {
      EmitMemory(load, load->getPointerOperand(), load, false);
    }
  } else if (const auto* store = llvm::dyn_cast< llvm::StoreInst >(&instruction)) {
    if (!EmitDirectStore(*store)) {
      EmitMemory(store, store->getPointerOperand(), store->getValueOperand(), true);
    }
  } else if (const auto* call = llvm::dyn_cast< llvm::CallInst >(&instruction)) {
    EmitCall(*call);
  } else if (const auto* branch = llvm::dyn_cast< llvm::SwitchInst >(&instruction)) {
    EmitSwitch(*branch);
  } else if (const auto* freeze = llvm::dyn_cast< llvm::FreezeInst >(&instruction)) {
    CopyWords(Slot(freeze), freeze->getOperand(0));
  } else if (const auto* select = llvm::dyn_cast< llvm::SelectInst >(&instruction)) {
    EmitSelect(select, EmitCondition(select->getCondition()), select->getTrueValue(),
               select->getFalseValue());
  } else if (const auto* compare = llvm::dyn_cast< llvm::ICmpInst >(&instruction)) {
    if (!IsPartOfBranch(*compare)) {
      const auto* type = compare->getType();
      EmitSelect(
          compare,
          EmitCompare(compare->getPredicate(), compare->getOperand(0), compare->getOperand(1)),
          llvm::ConstantInt::getTrue(type->getContext()),
          llvm::ConstantInt::getFalse(type->getContext()));
    }
  } else if (const auto* jump = llvm::dyn_cast< llvm::UncondBrInst >(&instruction)) {
    EmitEdge(jump->getParent(), jump->getSuccessor(0));
  } else if (const auto* jump = llvm::dyn_cast< llvm::CondBrInst >(&instruction)) {
    EmitBranch(*jump);
  } else if (const auto* result = llvm::dyn_cast< llvm::ReturnInst >(&instruction)) {
    const auto* last = llvm::dyn_cast_or_null< llvm::CallInst >(result->getPrevNode());
    if (last && last->isMustTailCall()) {
      return;
    }

    if (const llvm::Value* value = result->getReturnValue()) {
      CopyWords(SValue(mFrame.mSymbol, 0) + (ReturnWords(*mFunction) - Words(value)), value);
    }

    if (FindInterrupt(*mFunction)) {
      for (int i = 0; const std::uint16_t saved : kSaved) {
        mOut.Load(static_cast< Register >(saved), SValue(mFrame.mSymbol, mFrame.mSavedSlot) + i++);
      }

      mOut.Word(0x02ff); // rti
    } else if (IsEntry(*mFunction)) {
      mOut.Halt();
    } else {
      mOut.Return();
    }
  } else if (llvm::isa< llvm::UnreachableInst >(instruction)) {
    // Instructions that do not return, such as rti, are trusted.
    const auto* last = llvm::dyn_cast_or_null< llvm::CallInst >(instruction.getPrevNode());
    const llvm::Function* callee = last ? last->getCalledFunction() : nullptr;
    if (!callee || !last->doesNotReturn() || !(FindInstruction(*callee) || IsWord(*callee))) {
      mOut.Halt();
    }
  } else if (!llvm::isa< llvm::PHINode >(instruction) &&
             !llvm::isa< llvm::AllocaInst >(instruction)) {
    Fail(&instruction, "unsupported instruction");
  }
}

void CCodeGenerator::EmitFunction(const llvm::Function& function) {
  mFunction = &function;
  mOut = {};
  mTailEnd.reset();
  mExitEnd.reset();
  mBlocks.clear();
  for (const llvm::BasicBlock& block : function) {
    mBlocks[&block] = mOut.NewLabel();
  }

  PlaceFrame(function);
  const auto interrupt = FindInterrupt(function);
  if (interrupt) {
    for (int i = 0; const std::uint16_t saved : kSaved) {
      mOut.Store(SValue(mFrame.mSymbol, mFrame.mSavedSlot) + i++, static_cast< Register >(saved));
    }
  }

  std::vector< const llvm::BasicBlock* > blocks;
  for (const llvm::BasicBlock& block : function) {
    if (!IsLeftOut(&block)) {
      blocks.push_back(&block);
    }
  }

  for (std::size_t i = 0; i < blocks.size(); ++i) {
    mNextBlock = i + 1 < blocks.size() ? blocks[i + 1] : nullptr;
    mOut.Bind(mBlocks[blocks[i]]);
    for (const llvm::Instruction& instruction : *blocks[i]) {
      Emit(instruction);
    }
  }

  mNextBlock = nullptr;
  // Nothing should run on from a function that does not return.
  const bool isExit = mOut.Address() == mExitEnd;
  const bool isEnd =
      mOut.Address() == mTailEnd || llvm::isa< llvm::UnreachableInst >(blocks.back()->back());
  if (isExit || (IsDeclaredNoReturn(function) && !isEnd)) {
    mOut.Halt();
  }

  if (!mLoops.empty()) {
    Fail(nullptr, "a loop has no end");
    return;
  }

  const auto self = static_cast< std::uint32_t >(mObject.mSymbols.size());
  mObject.mSymbols.push_back({.mName = "", .mType = ESymbol::Section, .mBinding = EBinding::Local});
  SCode code = mOut.Finish(self);
  const std::string name = function.getName().str();
  const std::uint32_t section =
      AddSection({.mKind = interrupt           ? ESection::Interrupt
                           : IsEntry(function) ? ESection::Entry
                                               : ESection::Function,
                  .mName = name,
                  .mNumber = interrupt.value_or(0),
                  .mSize = static_cast< std::uint32_t >(code.mWords.size()),
                  .mWords = std::move(code.mWords),
                  .mRelocations = std::move(code.mRelocations)},
                 function);
  mObject.mSymbols[self].mSection = section;
  mObject.mSymbols[mFrame.mSymbol].mSection =
      static_cast< std::uint32_t >(mObject.mSections.size());
  mObject.mSymbols[mFrame.mSymbol].mSize = mFrame.mSize;
  mObject.mSections.push_back(
      {.mKind = ESection::Frame, .mName = name, .mSize = mFrame.mSize, .mFunction = section});
  mFunction = nullptr;
}

// Tables in program memory.
void CCodeGenerator::EmitTable(const llvm::GlobalVariable& table) {
  const std::uint64_t words = (mLayout.getTypeAllocSize(table.getValueType()) + 1) / 2;
  if (words > kDataWords) {
    Fail(nullptr, "a table does not fit in program memory");
    return;
  }

  SSection section{.mKind = ESection::Table,
                   .mName = table.getName().str(),
                   .mSize = static_cast< std::uint32_t >(words)};
  section.mWords.resize(words);
  mAllowsCode = true;
  Initialize(table.getInitializer(), 0, section);
  mAllowsCode = false;
  AddSection(std::move(section), table);
}

// Functions and tables as they are in the source, then those from headers, and last the shared
// divisions.
/// The same file can have several spellings, such as "source.c" and "../directory/source.c".
static std::string FullPath(const llvm::DIScope& scope) {
  llvm::SmallString< 256 > path = scope.getFilename();
  llvm::sys::path::make_absolute(scope.getDirectory(), path);
  llvm::sys::path::native(path);
  llvm::sys::path::remove_dots(path, true);
  return path.str().str();
}

std::vector< const llvm::GlobalObject* > CCodeGenerator::OrderCode() {
  std::vector< const llvm::GlobalObject* > code;
  for (const llvm::Function& function : mModule) {
    if (!function.isDeclaration() && !function.hasAvailableExternallyLinkage()) {
      code.push_back(&function);
    }
  }

  for (const llvm::GlobalVariable& global : mModule.globals()) {
    if (FindTable(global) && global.hasInitializer() && !global.hasAvailableExternallyLinkage()) {
      code.push_back(&global);
    }
  }

  std::ranges::stable_sort(code, {}, [](const llvm::GlobalObject* object) {
    if (const auto line = FindTable(*object)) {
      return std::tuple(false, *line == 0, static_cast< unsigned >(*line));
    }

    const llvm::DISubprogram* program = llvm::cast< llvm::Function >(object)->getSubprogram();
    const bool isMainFile = program && FullPath(*program) == FullPath(*program->getUnit());
    return std::tuple(!program, !isMainFile, program ? program->getLine() : 0);
  });

  return code;
}

llvm::Expected< SObject > CCodeGenerator::Run() {
  mObject.mPath = mModule.getSourceFileName();
  if (const llvm::Function* main = mModule.getFunction("main"); main && main->arg_size() != 0) {
    Fail(nullptr, "main cannot have parameters");
  }

  llvm::SmallVector< llvm::GlobalValue* > kept;
  llvm::collectUsedGlobalVariables(mModule, kept, false);
  mKept.insert(kept.begin(), kept.end());

  RemoveUnused();
  ExpandOverflowTests();
  ExpandDivisions();
  for (const llvm::GlobalVariable& global : mModule.globals()) {
    EmitGlobal(global);
  }

  for (const llvm::GlobalObject* code : OrderCode()) {
    if (!mError.empty()) {
      break;
    }

    if (const auto* table = llvm::dyn_cast< llvm::GlobalVariable >(code)) {
      EmitTable(*table);
    } else {
      EmitFunction(*llvm::cast< llvm::Function >(code));
    }
  }

  if (!mError.empty()) {
    return llvm::createStringError(mError);
  }

  return std::move(mObject);
}

} // namespace

llvm::Expected< SObject > CompileToObject(llvm::Module& module) {
  return CCodeGenerator(module).Run();
}

} // namespace dsp
