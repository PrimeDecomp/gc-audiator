// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/Attributes.hpp"

#include <clang/AST/ASTContext.h>
#include <clang/AST/Attr.h>
#include <clang/AST/Decl.h>
#include <clang/AST/DeclCXX.h>
#include <clang/AST/Expr.h>
#include <clang/Basic/SourceManager.h>
#include <clang/Sema/ParsedAttr.h>
#include <clang/Sema/Sema.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

namespace dsp {
namespace {

constexpr llvm::StringLiteral kInterruptSection = "dsp.interrupt.";
constexpr llvm::StringLiteral kPortSection = "dsp.port.";
constexpr llvm::StringLiteral kRegisterSection = "dsp.reg.";
constexpr llvm::StringLiteral kRomSection = "dsp.rom.";
constexpr llvm::StringLiteral kInstructionSection = "dsp.instruction.";
constexpr llvm::StringLiteral kLoaderSection = "dsp.loader.";
constexpr llvm::StringLiteral kConditionSection = "dsp.condition.";
constexpr llvm::StringLiteral kWordSection = "dsp.word.";
constexpr llvm::StringLiteral kLoopSection = "dsp.loop.";
constexpr llvm::StringLiteral kEndLoopSection = "dsp.end_loop.";
constexpr llvm::StringLiteral kCodeSection = "dsp.code.";
constexpr llvm::StringLiteral kTableSection = "dsp.table.";
constexpr llvm::StringLiteral kEntrySection = "dsp.entry.";

constexpr llvm::StringLiteral kNoReturn = "dsp-noreturn"; // an attribute of LLVM

template < unsigned N >
void Report(clang::Sema& sema, clang::SourceLocation where, const char (&message)[N]) {
  sema.Diag(where, sema.getDiagnostics().getCustomDiagID(clang::DiagnosticsEngine::Error, message));
}

// Returns nothing, after an error, if the argument is not a constant in the range.
std::optional< std::uint16_t > ReadNumber(clang::Sema& sema, const clang::ParsedAttr& attribute,
                                          std::int64_t low, std::int64_t high) {
  const clang::Expr* argument = attribute.isArgExpr(0) ? attribute.getArgAsExpr(0) : nullptr;
  if (argument && !argument->isValueDependent()) {
    const auto value = argument->getIntegerConstantExpr(sema.getASTContext());
    if (value && *value >= low && *value <= high) {
      return static_cast< std::uint16_t >(value->getExtValue());
    }
  }

  const unsigned id = sema.getDiagnostics().getCustomDiagID(clang::DiagnosticsEngine::Error,
                                                            "%0 needs a constant from %1 to %2");
  sema.Diag(attribute.getLoc(), id)
      << attribute << static_cast< int >(low) << static_cast< int >(high);
  return std::nullopt;
}

void SetSection(clang::Sema& sema, clang::Decl* declaration, const clang::ParsedAttr& attribute,
                llvm::StringRef prefix, std::uint16_t number) {
  declaration->addAttr(clang::SectionAttr::CreateImplicit(
      sema.getASTContext(), (prefix + llvm::utohexstr(number)).str(), attribute.getRange()));
}

// Whether a variable can stand for a port or register. Those of a function become volatile here.
bool IsBindable(clang::Sema& sema, const clang::VarDecl* variable) {
  if (!variable || llvm::isa< clang::ParmVarDecl >(variable)) {
    return false;
  }

  return variable->hasLocalStorage() ||
         sema.getASTContext().getBaseElementType(variable->getType()).isVolatileQualified();
}

// The section has the place of the definition, which a declaration in a header cannot know.
void ForgetTable(clang::Decl* declaration) {
  const auto& variable = *llvm::cast< clang::VarDecl >(declaration);
  for (clang::NamedDecl* other : variable.getDeclContext()->lookup(variable.getDeclName())) {
    const auto* section = other->getAttr< clang::SectionAttr >();
    if (other != declaration && section && section->getName().starts_with(kTableSection)) {
      other->dropAttr< clang::SectionAttr >();
    }
  }
}

// Lets a variable stand for a port or register.
void Bind(clang::Sema& sema, clang::Decl* declaration, const clang::ParsedAttr& attribute,
          llvm::StringRef prefix, std::uint16_t number) {
  auto* variable = llvm::cast< clang::VarDecl >(declaration);
  if (!variable->hasLocalStorage()) {
    SetSection(sema, declaration, attribute, prefix, number);
    return;
  }

  // Variables of functions have no section. BindVariables finds the annotation.
  clang::ASTContext& context = sema.getASTContext();
  variable->setType(context.getVolatileType(variable->getType()));
  variable->addAttr(clang::AnnotateAttr::CreateImplicit(
      context, (prefix + llvm::utohexstr(number)).str(), nullptr, 0));
}

// The names of the registers, in the order of their numbers.
constexpr llvm::StringLiteral kRegisters[] = {
    "AR0",   "AR1",   "AR2",    "AR3",     "IX0",    "IX1",     "IX2",   "IX3",   "WR0",
    "WR1",   "WR2",   "WR3",    "ST0",     "ST1",    "ST2",     "ST3",   "AC0.H", "AC1.H",
    "CR",    "SR",    "PROD.L", "PROD.M1", "PROD.H", "PROD.M2", "AX0.L", "AX1.L", "AX0.H",
    "AX1.H", "AC0.L", "AC1.L",  "AC0.M",   "AC1.M",  "ACC0",    "ACC1"};
constexpr std::ptrdiff_t kFirstAccumulator = 32;

struct SName {
  llvm::StringLiteral mName;
  std::uint16_t mNumber;
};

// From Duddie's GameCube DSP User's Manual.
constexpr SName kPorts[] = {
    {"COEF", 0xffa0},  {"DSCR", 0xffc9},    {"DSBL", 0xffcb},       {"DSPA", 0xffcd},
    {"DSMAH", 0xffce}, {"DSMAL", 0xffcf},   {"FORMAT", 0xffd1},     {"ACDRAW", 0xffd3},
    {"ACSAH", 0xffd4}, {"ACSAL", 0xffd5},   {"ACEAH", 0xffd6},      {"ACEAL", 0xffd7},
    {"ACCAH", 0xffd8}, {"ACCAL", 0xffd9},   {"PRED_SCALE", 0xffda}, {"YN1", 0xffdb},
    {"YN2", 0xffdc},   {"ACDSAMP", 0xffdd}, {"GAIN", 0xffde},       {"ACIN", 0xffdf},
    {"AMDM", 0xffef},  {"DIRQ", 0xfffb},    {"DMBH", 0xfffc},       {"DMBL", 0xfffd},
    {"CMBH", 0xfffe},  {"CMBL", 0xffff}};

constexpr SName kInterrupts[] = {{"stack_overflow", 1},
                                 {"accelerator_read_end", 3},
                                 {"accelerator_write_end", 4},
                                 {"accelerator_sample_end", 5},
                                 {"cpu_mail", 7}};

// The text of an argument, or nothing if it is not a string.
std::optional< llvm::StringRef > FindText(const clang::ParsedAttr& attribute) {
  const clang::Expr* argument = attribute.isArgExpr(0) ? attribute.getArgAsExpr(0) : nullptr;
  const auto* text =
      argument ? llvm::dyn_cast< clang::StringLiteral >(argument->IgnoreParenImpCasts()) : nullptr;
  return text ? std::optional(text->getString()) : std::nullopt;
}

// An argument can be a number, or the name of one.
std::optional< std::uint16_t > ReadNumberOrName(clang::Sema& sema,
                                                const clang::ParsedAttr& attribute,
                                                std::int64_t low, std::int64_t high,
                                                llvm::ArrayRef< SName > names) {
  const auto text = FindText(attribute);
  if (!text || names.empty()) {
    return ReadNumber(sema, attribute, low, high);
  }

  const auto* found = llvm::find_if(names, [&](const SName& name) { return name.mName == *text; });
  if (found != names.end()) {
    return found->mNumber;
  }

  std::string known;
  for (const SName& name : names) {
    known += (known.empty() ? "" : ", ") + name.mName.str();
  }

  const unsigned id = sema.getDiagnostics().getCustomDiagID(
      clang::DiagnosticsEngine::Error, "%0 does not know the name '%1'; there are %2");
  sema.Diag(attribute.getLoc(), id) << attribute << *text << known;
  return std::nullopt;
}

bool IsPlainFunction(const clang::Decl* declaration) {
  const auto* function = llvm::dyn_cast< clang::FunctionDecl >(declaration);
  const auto* method = llvm::dyn_cast< clang::CXXMethodDecl >(declaration);
  return function && !(method && method->isInstance()) && function->getNumParams() == 0 &&
         !function->isVariadic() && function->getReturnType()->isVoidType();
}

// Clang only parses the argument of an attribute that it knows, and looks for those of plugins
// without their scope. So the spellings also include the plain names.
class CAttribute : public clang::ParsedAttrInfo {
protected:
  CAttribute(const char* scoped, const char* plain, const char* gnu, unsigned arguments)
  : mSpellings{
        Spelling{clang::ParsedAttr::AS_CXX11, scoped}, Spelling{clang::ParsedAttr::AS_CXX11, plain},
        Spelling{clang::ParsedAttr::AS_C23, scoped}, Spelling{clang::ParsedAttr::AS_C23, plain},
        Spelling{clang::ParsedAttr::AS_GNU, gnu}} {
    Spellings = mSpellings;
    NumArgs = arguments;
  }

private:
  Spelling mSpellings[5];
};

// Attributes with a number, for functions without parameters or result.
class CFunctionAttribute : public CAttribute {
public:
  bool diagAppertainsToDecl(clang::Sema& sema, const clang::ParsedAttr& attribute,
                            const clang::Decl* declaration) const override {
    if (IsPlainFunction(declaration)) {
      return true;
    }

    Report(sema, attribute.getLoc(), "must be a function without parameters or result");
    return false;
  }

  AttrHandling handleDeclAttribute(clang::Sema& sema, clang::Decl* declaration,
                                   const clang::ParsedAttr& attribute) const override {
    std::uint16_t number = 0;
    if (NumArgs != 0) {
      const auto argument = ReadNumberOrName(sema, attribute, mLow, mHigh, mNames);
      if (!argument) {
        return AttributeNotApplied;
      }

      number = *argument;
    }

    SetSection(sema, declaration, attribute, mPrefix, number);
    if (mIsKept) {
      declaration->addAttr(clang::UsedAttr::CreateImplicit(sema.getASTContext()));
    }

    if (mIsInstruction) {
      declaration->addAttr(clang::NoMergeAttr::CreateImplicit(sema.getASTContext()));
    }

    return AttributeApplied;
  }

protected:
  using CAttribute::CAttribute;

  llvm::StringRef mPrefix;
  llvm::ArrayRef< SName > mNames;
  std::int64_t mLow = 0;
  std::int64_t mHigh = 0xffff;
  bool mIsKept = false;        // even if nothing calls it
  bool mIsInstruction = false; // every call is one, so LLVM must not join calls
};

class CInterruptAttribute final : public CFunctionAttribute {
public:
  CInterruptAttribute() : CFunctionAttribute("dsp::interrupt", "interrupt", "dsp_interrupt", 1) {
    mPrefix = kInterruptSection;
    mNames = kInterrupts;
    mLow = 1;
    mHigh = 7;
    mIsKept = true;
  }
};

class CEntryAttribute final : public CFunctionAttribute {
public:
  CEntryAttribute() : CFunctionAttribute("dsp::entry", "entry", "dsp_entry", 0) {
    mPrefix = kEntrySection;
    mIsKept = true;
  }
};

class CRomAttribute final : public CFunctionAttribute {
public:
  CRomAttribute() : CFunctionAttribute("dsp::rom", "rom", "dsp_rom", 1) { mPrefix = kRomSection; }
};

class CInstructionAttribute final : public CFunctionAttribute {
public:
  CInstructionAttribute()
  : CFunctionAttribute("dsp::instruction", "instruction", "dsp_instruction", 1) {
    mPrefix = kInstructionSection;
    mIsInstruction = true;
  }
};

class CLoaderAttribute final : public CFunctionAttribute {
public:
  CLoaderAttribute() : CFunctionAttribute("dsp::loader", "loader", "dsp_loader", 1) {
    mPrefix = kLoaderSection;
    mIsInstruction = true;
  }
};

class CConditionAttribute final : public CFunctionAttribute {
public:
  CConditionAttribute() : CFunctionAttribute("dsp::condition", "condition", "dsp_condition", 1) {
    mPrefix = kConditionSection;
    mHigh = 14;
    mIsInstruction = true;
  }

  bool diagAppertainsToDecl(clang::Sema& sema, const clang::ParsedAttr& attribute,
                            const clang::Decl* declaration) const override {
    const auto* function = llvm::dyn_cast< clang::FunctionDecl >(declaration);
    if (function && function->getNumParams() == 0 && function->getReturnType()->isBooleanType()) {
      return true;
    }

    Report(sema, attribute.getLoc(),
           "a condition must be a function without parameters that returns bool");
    return false;
  }
};

class CEndLoopAttribute final : public CFunctionAttribute {
public:
  CEndLoopAttribute() : CFunctionAttribute("dsp::end_loop", "end_loop", "dsp_end_loop", 0) {
    mPrefix = kEndLoopSection;
    mIsInstruction = true;
  }
};

// Functions whose parameters are the words of an instruction.
class CWordAttribute : public CFunctionAttribute {
public:
  CWordAttribute() : CWordAttribute("dsp::word", "word", "dsp_word", kWordSection) {}
  CWordAttribute(const char* scoped, const char* plain, const char* gnu, llvm::StringRef prefix)
  : CFunctionAttribute(scoped, plain, gnu, 0) {
    mPrefix = prefix;
    mIsInstruction = true;
  }

  bool diagAppertainsToDecl(clang::Sema& sema, const clang::ParsedAttr& attribute,
                            const clang::Decl* declaration) const override {
    const auto* function = llvm::dyn_cast< clang::FunctionDecl >(declaration);
    if (function && function->getNumParams() != 0 && function->getReturnType()->isVoidType()) {
      return true;
    }

    Report(sema, attribute.getLoc(), "must be a function with words as parameters");
    return false;
  }
};

class CLoopAttribute final : public CWordAttribute {
public:
  CLoopAttribute() : CWordAttribute("dsp::loop", "loop", "dsp_loop", kLoopSection) {}
};

class CPortAttribute final : public CAttribute {
public:
  CPortAttribute() : CAttribute("dsp::port", "port", "dsp_port", 1) {}

  bool diagAppertainsToDecl(clang::Sema& sema, const clang::ParsedAttr& attribute,
                            const clang::Decl* declaration) const override {
    if (IsBindable(sema, llvm::dyn_cast< clang::VarDecl >(declaration))) {
      return true;
    }

    Report(sema, attribute.getLoc(), "a port must be a variable of a function, or a volatile one");
    return false;
  }

  AttrHandling handleDeclAttribute(clang::Sema& sema, clang::Decl* declaration,
                                   const clang::ParsedAttr& attribute) const override {
    const auto address = ReadNumberOrName(sema, attribute, 0, 0xffff, kPorts);
    if (!address) {
      return AttributeNotApplied;
    }

    Bind(sema, declaration, attribute, kPortSection, *address);
    return AttributeApplied;
  }
};

class CRegisterAttribute final : public CAttribute {
public:
  CRegisterAttribute() : CAttribute("dsp::reg", "reg", "dsp_reg", 1) {}

  bool diagAppertainsToDecl(clang::Sema& sema, const clang::ParsedAttr& attribute,
                            const clang::Decl* declaration) const override {
    const auto* variable = llvm::dyn_cast< clang::VarDecl >(declaration);
    if (IsBindable(sema, variable) && variable->getType()->isIntegerType()) {
      return true;
    }

    Report(sema, attribute.getLoc(),
           "a register must be an integer of a function, or a volatile one");
    return false;
  }

  AttrHandling handleDeclAttribute(clang::Sema& sema, clang::Decl* declaration,
                                   const clang::ParsedAttr& attribute) const override {
    const auto name = FindText(attribute);
    const auto* found = name ? llvm::find(kRegisters, *name) : std::end(kRegisters);
    if (found == std::end(kRegisters)) {
      Report(sema, attribute.getLoc(), "needs the name of a register, such as \"AC0.M\"");
      return AttributeNotApplied;
    }

    const std::ptrdiff_t number = found - std::begin(kRegisters);
    const auto* variable = llvm::cast< clang::VarDecl >(declaration);
    if (sema.getASTContext().getTypeSize(variable->getType()) !=
        (number < kFirstAccumulator ? 16u : 32u)) {
      Report(sema, attribute.getLoc(), "ACC0 and ACC1 have 32 bits, and other registers 16");
      return AttributeNotApplied;
    }

    Bind(sema, declaration, attribute, kRegisterSection, static_cast< std::uint16_t >(number));
    return AttributeApplied;
  }
};

class CCodeAttribute final : public CAttribute {
public:
  CCodeAttribute() : CAttribute("dsp::code", "code", "dsp_code", 0) { OptArgs = 1; }

  bool diagAppertainsToDecl(clang::Sema& sema, const clang::ParsedAttr& attribute,
                            const clang::Decl* declaration) const override {
    const auto* variable = llvm::dyn_cast< clang::VarDecl >(declaration);
    if (variable && variable->hasGlobalStorage() &&
        sema.getASTContext().getBaseElementType(variable->getType()).isConstQualified()) {
      return true;
    }

    Report(sema, attribute.getLoc(), "must be a global constant");
    return false;
  }

  AttrHandling handleDeclAttribute(clang::Sema& sema, clang::Decl* declaration,
                                   const clang::ParsedAttr& attribute) const override {
    // Without an address, the linker finds a place between the functions.
    if (attribute.getNumArgs() == 0) {
      const clang::SourceManager& sources = sema.getSourceManager();
      const clang::SourceLocation place = declaration->getLocation();
      const unsigned line = sources.isInMainFile(place) ? sources.getExpansionLineNumber(place) : 0;
      ForgetTable(declaration);
      SetSection(sema, declaration, attribute, kTableSection,
                 static_cast< std::uint16_t >(std::min(line, 0xffffu)));
      return AttributeApplied;
    }

    const auto address = ReadNumber(sema, attribute, 0, 0xfff);
    if (!address) {
      return AttributeNotApplied;
    }

    SetSection(sema, declaration, attribute, kCodeSection, *address);
    declaration->addAttr(clang::UsedAttr::CreateImplicit(sema.getASTContext()));
    return AttributeApplied;
  }
};

std::optional< std::uint16_t > FindNumber(const llvm::GlobalObject& object,
                                          llvm::StringRef prefix) {
  llvm::StringRef section = object.getSection();
  std::uint16_t number = 0;
  if (!section.consume_front(prefix) || section.getAsInteger(16, number)) {
    return std::nullopt;
  }

  return number;
}

} // namespace

void RegisterAttributes() {
  using Registry = clang::ParsedAttrInfoRegistry;
  static const Registry::Add< CInterruptAttribute > sInterrupt("dsp-interrupt", "Handler");
  static const Registry::Add< CPortAttribute > sPort("dsp-port", "Variable at a word address");
  static const Registry::Add< CRegisterAttribute > sRegister("dsp-reg", "Register");
  static const Registry::Add< CRomAttribute > sRom("dsp-rom", "Function at an address");
  static const Registry::Add< CInstructionAttribute > sInstruction("dsp-instruction",
                                                                   "Instruction");
  static const Registry::Add< CLoaderAttribute > sLoader("dsp-loader", "Jump with a way back");
  static const Registry::Add< CConditionAttribute > sCondition("dsp-condition", "Test of $SR");
  static const Registry::Add< CWordAttribute > sWord("dsp-word", "Instruction from its words");
  static const Registry::Add< CLoopAttribute > sLoop("dsp-loop", "Start of a loop");
  static const Registry::Add< CEndLoopAttribute > sEndLoop("dsp-end-loop", "End of a loop");
  static const Registry::Add< CCodeAttribute > sCode("dsp-code", "Words in the program");
  static const Registry::Add< CEntryAttribute > sEntry("dsp-entry", "Start of the program");
}

std::optional< std::uint16_t > FindInterrupt(const llvm::GlobalObject& object) {
  return FindNumber(object, kInterruptSection);
}

std::optional< std::uint16_t > FindPort(const llvm::GlobalObject& object) {
  return FindNumber(object, kPortSection);
}

std::optional< std::uint16_t > FindRegister(const llvm::GlobalObject& object) {
  return FindNumber(object, kRegisterSection);
}

std::optional< std::uint16_t > FindRom(const llvm::GlobalObject& object) {
  return FindNumber(object, kRomSection);
}

std::optional< std::uint16_t > FindInstruction(const llvm::GlobalObject& object) {
  return FindNumber(object, kInstructionSection);
}

std::optional< std::uint16_t > FindLoader(const llvm::GlobalObject& object) {
  return FindNumber(object, kLoaderSection);
}

std::optional< std::uint16_t > FindCondition(const llvm::GlobalObject& object) {
  return FindNumber(object, kConditionSection);
}

bool IsWord(const llvm::GlobalObject& object) {
  return FindNumber(object, kWordSection).has_value();
}

bool IsLoop(const llvm::GlobalObject& object) {
  return FindNumber(object, kLoopSection).has_value();
}

bool IsEndLoop(const llvm::GlobalObject& object) {
  return FindNumber(object, kEndLoopSection).has_value();
}

std::optional< std::uint16_t > FindCode(const llvm::GlobalObject& object) {
  return FindNumber(object, kCodeSection);
}

std::optional< std::uint16_t > FindTable(const llvm::GlobalObject& object) {
  return FindNumber(object, kTableSection);
}

bool IsEntry(const llvm::GlobalObject& object) {
  return FindNumber(object, kEntrySection).has_value();
}

void BindVariables(llvm::Module& module) {
  for (llvm::Function& function : module) {
    for (llvm::Instruction& instruction :
         llvm::make_early_inc_range(llvm::instructions(function))) {
      auto* note = llvm::dyn_cast< llvm::IntrinsicInst >(&instruction);
      if (!note || note->getIntrinsicID() != llvm::Intrinsic::var_annotation) {
        continue;
      }

      llvm::StringRef text;
      auto* variable =
          llvm::dyn_cast< llvm::AllocaInst >(note->getArgOperand(0)->stripPointerCasts());
      if (!variable || !llvm::getConstantStringInfo(note->getArgOperand(1), text) ||
          !(text.starts_with(kPortSection) || text.starts_with(kRegisterSection))) {
        continue;
      }

      // The same as a global variable with the attribute, which has no place of its own either.
      auto* global = new llvm::GlobalVariable(module, variable->getAllocatedType(), false,
                                              llvm::GlobalValue::ExternalLinkage, nullptr,
                                              function.getName() + "." + variable->getName());
      global->setSection(text);
      global->setAlignment(variable->getAlign());

      note->eraseFromParent();
      for (llvm::User* user : llvm::make_early_inc_range(variable->users())) {
        auto* other = llvm::dyn_cast< llvm::IntrinsicInst >(user);
        if (other && other->isLifetimeStartOrEnd()) {
          other->eraseFromParent();
        }
      }

      variable->replaceAllUsesWith(global);
    }
  }
}

void MarkNoReturn(llvm::Module& module) {
  for (llvm::Function& function : module) {
    if (function.doesNotReturn()) {
      function.addFnAttr(kNoReturn);
    }
  }
}

void MarkBarriers(llvm::Module& module) {
  for (llvm::Function& function : module) {
    for (llvm::Instruction& instruction : llvm::instructions(function)) {
      auto* call = llvm::dyn_cast< llvm::CallBase >(&instruction);
      if (call == nullptr || !call->isInlineAsm()) {
        continue;
      }

      const auto* assembly = llvm::cast< llvm::InlineAsm >(call->getCalledOperand());
      if (assembly->hasSideEffects() && assembly->getAsmString().empty()) {
        call->setConvergent();
        function.setConvergent();
      }
    }
  }
}

bool IsDeclaredNoReturn(const llvm::Function& function) {
  return function.hasFnAttribute(kNoReturn);
}

} // namespace dsp
