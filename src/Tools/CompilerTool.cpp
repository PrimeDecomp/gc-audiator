// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/Backend.hpp"
#include "Output.hpp"
#include "SourceOptions.hpp"
#include "Tools.hpp"

#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>

#include <optional>

namespace dsp::tools {

namespace cl = llvm::cl;

cl::SubCommand gCompileCommand("cc", "Compile C and C++ files to objects or a DSP program");

namespace {

cl::list< std::string > sInputs(cl::Positional, cl::OneOrMore,
                                cl::desc("<source, object and library files>"),
                                cl::sub(gCompileCommand));
cl::opt< std::string > sOutput("o", cl::value_desc("file"),
                               cl::desc("Program to write, as big-endian words, or as ELF if the "
                                        "name ends in .elf, or object with -c"),
                               cl::sub(gCompileCommand));
cl::opt< bool > sIsObject("c", cl::desc("Write an object for each source file, without linking"),
                          cl::sub(gCompileCommand));

cl::opt< bool > sSaveIr("save-ir",
                        cl::desc("Also write the LLVM IR of each source file, to NAME.ll beside "
                                 "what -o names"),
                        cl::sub(gCompileCommand));

// Next to the output, with the name of the source.
std::string PathBesideOutput(const std::string& source, const char* extension) {
  llvm::SmallString< 128 > path(llvm::sys::path::parent_path(sOutput));
  llvm::sys::path::append(path, llvm::sys::path::stem(source) + extension);
  return path.str().str();
}

// Returns nothing after an error, which has been printed.
std::optional< SObject > Compile(const std::string& path) {
  llvm::LLVMContext context;
  const auto module = CompileSource(path, context);
  if (!module) {
    return std::nullopt;
  }

  if (sSaveIr) { // first, because the IR helps with errors in what follows
    const std::string output = PathBesideOutput(path, ".ll");
    std::error_code error;
    llvm::raw_fd_ostream file(output, error);
    if (error) {
      PrintError(llvm::createStringError("cannot write " + output + ": " + error.message()));
      return std::nullopt;
    }

    module->print(file, nullptr);
  }

  auto object = CompileToObject(*module);
  if (!object) {
    PrintError(object.takeError());
    return std::nullopt;
  }

  return std::move(*object);
}

int WriteObjects() {
  if (sInputs.size() > 1 && !sOutput.empty()) {
    return PrintError(llvm::createStringError("-o with -c needs a single source file"));
  }

  for (const std::string& path : sInputs) {
    if (IsObject(path)) {
      return PrintError(llvm::createStringError(path + ": is already an object"));
    }

    const auto object = Compile(path);
    if (!object) {
      return 1;
    }

    if (llvm::Error error = WriteObject(*object, sOutput.empty() ? PathBesideOutput(path, ".o")
                                                                 : sOutput.getValue())) {
      return PrintError(std::move(error));
    }
  }

  return 0;
}

} // namespace

int RunCompiler() {
  if (sIsObject) {
    return WriteObjects();
  }

  if (sOutput.empty()) {
    return PrintError(llvm::createStringError("name the program to write with -o"));
  }

  CLinkInputs inputs;
  for (const std::string& path : sInputs) {
    if (IsObject(path) || IsLibrary(path)) {
      if (!inputs.Add(path)) {
        return 1;
      }
    } else if (auto object = Compile(path)) {
      inputs.Add(std::move(*object));
    } else {
      return 1;
    }
  }

  return inputs.WriteProgram(sOutput);
}

} // namespace dsp::tools
