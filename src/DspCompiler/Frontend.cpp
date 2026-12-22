// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/Frontend.hpp"

#include "DspCompiler/Attributes.hpp"
#include "DspCompiler/CDspTargetInfo.hpp"

#include <clang/CodeGen/CodeGenAction.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/CompilerInvocation.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/VirtualFileSystem.h>
#include <llvm/Support/raw_ostream.h>

namespace dsp {
namespace {

// Clang has to create a target before CDspTargetInfo can replace it. This one is the closest.
constexpr const char* kStockTarget = "msp430";

class CPreparePass : public llvm::PassInfoMixin< CPreparePass > {
public:
  llvm::PreservedAnalyses run(llvm::Module& module, llvm::ModuleAnalysisManager&) {
    BindVariables(module);
    MarkNoReturn(module);
    MarkBarriers(module);
    return llvm::PreservedAnalyses::none();
  }

  static bool isRequired() { return true; }
};

// LLVM moves code that both sides of a branch have to before or after it. This may put it between a
// test of $SR and what sets it, or change the order in which a program uses registers. Its tables
// for switch may have bytes, which the DSP cannot address.
void SetOptimizerOptions() {
  auto& options = llvm::cl::getRegisteredOptions();
  for (const char* name :
       {"simplifycfg-hoist-common", "simplifycfg-sink-common", "switch-to-lookup"}) {
    const auto option = options.find(name);
    if (option != options.end() && option->second->getNumOccurrences() == 0) {
      option->second->addOccurrence(0, name, "false");
    }
  }
}

} // namespace

std::unique_ptr< llvm::Module >
CompileToIr(const std::string& path, const SFrontendOptions& options, llvm::LLVMContext& context) {
  RegisterAttributes();
  SetOptimizerOptions();
  const std::string clang =
      options.mClangDirectory.empty() ? CLANG_RESOURCE_DIR : options.mClangDirectory;
  std::vector< std::string > arguments{
      "-triple",
      kStockTarget,
      "-emit-llvm-only",
      "-fno-builtin",
      "-nostdsysteminc",
      "-debug-info-kind=line-tables-only", // for the order of functions, and for errors
      "-fno-unroll-loops",                 // only 4096 instruction words fit
      "-resource-dir",
      clang,
      "-internal-isystem",
      clang + "/include",
      "-main-file-name", // tells functions of the source from those of headers
      llvm::sys::path::filename(path).str(),
      "-O" + options.mOptimization};
  for (const std::string& include : options.mIncludePaths) {
    arguments.push_back("-I" + include);
  }

  for (const std::string& define : options.mDefines) {
    arguments.push_back("-D" + define);
  }

  arguments.push_back(path);
  std::vector< const char* > pointers;
  for (const std::string& argument : arguments) {
    pointers.push_back(argument.c_str());
  }

  clang::DiagnosticOptions diagnosticOptions;
  const auto diagnostics = clang::CompilerInstance::createDiagnostics(
      *llvm::vfs::getRealFileSystem(), diagnosticOptions,
      new clang::TextDiagnosticPrinter(llvm::errs(), diagnosticOptions));
  auto invocation = std::make_shared< clang::CompilerInvocation >();
  if (!clang::CompilerInvocation::CreateFromArgs(*invocation, pointers, *diagnostics)) {
    return nullptr;
  }

  invocation->getCodeGenOpts().PassBuilderCallbacks.push_back([](llvm::PassBuilder& builder) {
    builder.registerPipelineStartEPCallback(
        [](llvm::ModulePassManager& passes, llvm::OptimizationLevel) {
          passes.addPass(CPreparePass());
        });
  });

  clang::CompilerInstance compiler(std::move(invocation));
  compiler.createVirtualFileSystem();
  compiler.createDiagnostics();
  if (!compiler.createTarget()) {
    return nullptr;
  }

  compiler.setTarget(new CDspTargetInfo(compiler.getTarget()));
  compiler.getTarget().adjust(compiler.getDiagnostics(), compiler.getLangOpts(), nullptr);

  // CompilerInstance::ExecuteAction would create the target again.
  clang::EmitLLVMOnlyAction action(&context);
  for (const clang::FrontendInputFile& input : compiler.getFrontendOpts().Inputs) {
    if (!action.BeginSourceFile(compiler, input)) {
      return nullptr;
    }

    llvm::Error error = action.Execute();
    action.EndSourceFile();
    if (error) {
      llvm::errs() << llvm::toString(std::move(error)) << '\n';
      return nullptr;
    }
  }

  if (compiler.getDiagnostics().hasErrorOccurred()) {
    return nullptr;
  }

  return action.takeModule();
}

} // namespace dsp
