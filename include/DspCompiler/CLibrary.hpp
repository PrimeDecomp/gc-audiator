// SPDX-License-Identifier: GPL-2.0-or-later
//
// Archives of objects, in the usual format of ar. Programs only get the objects that they need.

#pragma once

#include "DspCompiler/Object.hpp"

#include <llvm/Object/Archive.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/MemoryBuffer.h>

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace dsp {

bool IsLibrary(const std::string& path);

class CLibrary {
public:
  static llvm::Expected< CLibrary > Open(const std::string& path);

  // The object that defines a symbol, or null. Gives each object only once.
  llvm::Expected< std::unique_ptr< SObject > > Take(const std::string& symbol);

private:
  llvm::Error ReadIndex();

  std::string mPath;
  std::unique_ptr< llvm::MemoryBuffer > mFile;
  std::unique_ptr< llvm::object::Archive > mArchive;
  std::map< std::string, std::uint64_t > mSymbols; // offsets of objects
  std::set< std::uint64_t > mTaken;
};

// Adds the objects from libraries that define what the others miss. Earlier libraries go first.
llvm::Error AddFromLibraries(std::vector< SObject >& objects, std::vector< CLibrary >& libraries);

// Puts objects into an archive, with an index of their symbols. Those with the name of one that is
// already there replace it.
llvm::Error UpdateLibrary(const std::string& path, const std::vector< std::string >& objects);
llvm::Expected< std::vector< std::string > > ListLibrary(const std::string& path);

} // namespace dsp
