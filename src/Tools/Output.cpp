// SPDX-License-Identifier: GPL-2.0-or-later

#include "Output.hpp"

#include "DspCompiler/Linker.hpp"
#include "Sdk.hpp"
#include "Tools.hpp"

#include <llvm/ADT/StringExtras.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>

namespace dsp::tools {
namespace {

namespace cl = llvm::cl;

cl::opt< bool > sNoLibrary("nostdlib", cl::desc("Do not link the SDK's library"),
                           cl::sub(gCompileCommand), cl::sub(gLinkCommand));
cl::opt< std::string > sHeader("header", cl::value_desc("file"),
                               cl::desc("Header to write with the locations of everything in the "
                                        "program (default: the program's name with .h added)"),
                               cl::sub(gCompileCommand), cl::sub(gLinkCommand));

} // namespace

int PrintError(llvm::Error error) {
  llvm::errs() << "error: " << llvm::toString(std::move(error)) << '\n';
  return 1;
}

bool CLinkInputs::Add(const std::string& path) {
  if (IsLibrary(path)) {
    auto library = CLibrary::Open(path);
    if (!library) {
      PrintError(library.takeError());
      return false;
    }

    mLibraries.push_back(std::move(*library));
    return true;
  }

  auto object = ReadObject(path);
  if (!object) {
    PrintError(object.takeError());
    return false;
  }

  mObjects.push_back(std::move(*object));
  return true;
}

int CLinkInputs::WriteProgram(const std::string& path) {
  if (!sNoLibrary && !Add(FindSdkLibrary())) {
    return 1;
  }

  if (llvm::Error error = AddFromLibraries(mObjects, mLibraries)) {
    return PrintError(std::move(error));
  }

  const std::string map = llvm::sys::path::extension(path).str();
  if (map == ".map" || map == ".o") {
    return PrintError(llvm::createStringError(path + ": programs cannot have this extension"));
  }

  auto program = Link(mObjects);
  if (!program) {
    return PrintError(program.takeError());
  }

  std::string prefix;
  for (const char letter : llvm::sys::path::stem(path)) {
    prefix += llvm::isAlnum(letter) ? llvm::toUpper(letter) : '_';
  }

  if (prefix.empty() || llvm::isDigit(prefix.front())) {
    prefix.insert(0, "DSP_");
  }

  const auto withExtension = [&](const char* extension) {
    llvm::SmallString< 128 > result(path);
    llvm::sys::path::replace_extension(result, extension);
    return result.str().str();
  };

  const std::string elf = withExtension(".elf");
  llvm::Error error = WriteFile(elf, MakeElf(*program));
  if (!error && path != elf) {
    error = WriteFile(path, MakeBinary(*program));
  }

  if (!error) {
    error = WriteFile(withExtension(".map"), MakeMap(*program));
  }

  if (!error) {
    error =
        WriteFile(sHeader.empty() ? path + ".h" : sHeader.getValue(), MakeHeader(*program, prefix));
  }

  return error ? PrintError(std::move(error)) : 0;
}

} // namespace dsp::tools
