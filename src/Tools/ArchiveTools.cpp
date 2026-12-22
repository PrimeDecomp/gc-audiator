// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/CLibrary.hpp"
#include "Output.hpp"
#include "Tools.hpp"

#include <llvm/Support/raw_ostream.h>

namespace dsp::tools {

namespace cl = llvm::cl;

cl::SubCommand gArchiveCommand("ar", "Put objects into a library");
cl::SubCommand gIndexCommand("ranlib", "Write the index of a library again");

namespace {

cl::opt< std::string > sOperation(cl::Positional, cl::Required, cl::desc("<operation>"),
                                  cl::sub(gArchiveCommand));
cl::opt< std::string > sLibrary(cl::Positional, cl::Required, cl::desc("<library>"),
                                cl::sub(gArchiveCommand));
cl::list< std::string > sObjects(cl::Positional, cl::desc("<object files>"),
                                 cl::sub(gArchiveCommand));
const cl::extrahelp sHelp("\nOPERATIONS of ar:\n\n"
                          "  r, q - add objects, or replace those with the same name\n"
                          "  s    - write the index again, as ranlib does\n"
                          "  t    - list the objects\n\n"
                          "  The index is always written, so c, s, D and U change nothing.\n");

cl::list< std::string > sLibraries(cl::Positional, cl::OneOrMore, cl::desc("<libraries>"),
                                   cl::sub(gIndexCommand));

} // namespace

int RunArchiver() {
  const llvm::StringRef operation = sOperation;
  const bool isList = operation.contains('t');
  if (operation.find_first_not_of("rqtcsDU") != llvm::StringRef::npos ||
      operation.find_first_of("rqts") == llvm::StringRef::npos) {
    return PrintError(llvm::createStringError("unknown operation " + operation));
  }

  if (!isList) {
    llvm::Error error = UpdateLibrary(sLibrary, {sObjects.begin(), sObjects.end()});
    return error ? PrintError(std::move(error)) : 0;
  }

  auto names = ListLibrary(sLibrary);
  if (!names) {
    return PrintError(names.takeError());
  }

  for (const std::string& name : *names) {
    llvm::outs() << name << '\n';
  }

  return 0;
}

int RunIndexer() {
  for (const std::string& path : sLibraries) {
    if (llvm::Error error = UpdateLibrary(path, {})) {
      return PrintError(std::move(error));
    }
  }

  return 0;
}

} // namespace dsp::tools
