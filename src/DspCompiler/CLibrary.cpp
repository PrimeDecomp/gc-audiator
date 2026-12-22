// SPDX-License-Identifier: GPL-2.0-or-later

#include "DspCompiler/CLibrary.hpp"

#include <llvm/BinaryFormat/Magic.h>
#include <llvm/Object/ArchiveWriter.h>
#include <llvm/Support/Endian.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>

#include <algorithm>

namespace dsp {
namespace {

using llvm::object::Archive;

llvm::Error Error(const std::string& path, llvm::Error error) {
  return llvm::createStringError(path + ": " + llvm::toString(std::move(error)));
}

using Visitor = llvm::function_ref< llvm::Error(const Archive::Child&) >;

llvm::Error ForEachMember(const Archive& archive, Visitor visit) {
  llvm::Error error = llvm::Error::success();
  for (const Archive::Child& member : archive.children(error)) {
    if (llvm::Error failure = visit(member)) {
      llvm::consumeError(std::move(error));
      return failure;
    }
  }

  return error;
}

llvm::Expected< SObject > ReadMember(const Archive::Child& member, const std::string& path) {
  auto name = member.getName();
  if (!name) {
    return Error(path, name.takeError());
  }

  auto contents = member.getBuffer();
  if (!contents) {
    return Error(path, contents.takeError());
  }

  return ReadObject(llvm::MemoryBufferRef(*contents, path), path + "(" + name->str() + ")");
}

} // namespace

bool IsLibrary(const std::string& path) {
  llvm::file_magic magic;
  return !llvm::identify_magic(path, magic) && magic == llvm::file_magic::archive;
}

llvm::Expected< CLibrary > CLibrary::Open(const std::string& path) {
  auto file = llvm::MemoryBuffer::getFile(path);
  if (!file) {
    return llvm::createStringError(path + ": " + file.getError().message());
  }

  auto archive = Archive::create((*file)->getMemBufferRef());
  if (!archive) {
    return Error(path, archive.takeError());
  }

  CLibrary library;
  library.mPath = path;
  library.mFile = std::move(*file);
  library.mArchive = std::move(*archive);
  if (llvm::Error error = library.ReadIndex()) {
    return error;
  }

  return library;
}

// Uses the index that ranlib makes, or looks into every object if there is none. LLVM trusts what
// the index says, so this reads it with checks: a count, that many offsets, and then the names.
llvm::Error CLibrary::ReadIndex() {
  if (mArchive->hasSymbolTable() && mArchive->kind() == Archive::K_GNU) {
    llvm::StringRef index = mArchive->getSymbolTable();
    const std::uint64_t count =
        index.size() < 4 ? 0 : llvm::support::endian::read32be(index.data());
    if (index.size() < 4 || count > index.size() / 4 - 1) {
      return llvm::createStringError(mPath + ": the index is damaged; run ranlib");
    }

    llvm::StringRef names = index.drop_front(4 + count * 4);
    for (std::uint64_t i = 0; i < count; ++i) {
      const auto [name, rest] = names.split('\0');
      mSymbols.emplace(name.str(), llvm::support::endian::read32be(index.data() + 4 + i * 4));
      names = rest;
    }

    return llvm::Error::success();
  }

  return ForEachMember(*mArchive, [&](const Archive::Child& member) -> llvm::Error {
    auto object = ReadMember(member, mPath);
    if (!object) {
      return object.takeError();
    }

    for (const SSymbol& symbol : object->mSymbols) {
      if (symbol.mBinding != EBinding::Local && symbol.mSection != SSymbol::kUndefined) {
        mSymbols.emplace(symbol.mName, member.getChildOffset());
      }
    }

    return llvm::Error::success();
  });
}

llvm::Expected< std::unique_ptr< SObject > > CLibrary::Take(const std::string& symbol) {
  const auto found = mSymbols.find(symbol);
  if (found == mSymbols.end() || !mTaken.insert(found->second).second) {
    return nullptr;
  }

  llvm::Error error = llvm::Error::success();
  for (const Archive::Child& member : mArchive->children(error)) {
    if (member.getChildOffset() == found->second) {
      llvm::consumeError(std::move(error));
      auto object = ReadMember(member, mPath);
      if (!object) {
        return object.takeError();
      }

      return std::make_unique< SObject >(std::move(*object));
    }
  }

  if (error) {
    return Error(mPath, std::move(error));
  }

  return llvm::createStringError(mPath + ": the index does not fit the contents; run ranlib");
}

llvm::Error AddFromLibraries(std::vector< SObject >& objects, std::vector< CLibrary >& libraries) {
  std::set< std::string > defined;
  std::vector< std::string > missing;
  const auto collect = [&](const SObject& object) {
    for (const SSymbol& symbol : object.mSymbols) {
      if (symbol.mBinding == EBinding::Local) {
        continue;
      }

      if (symbol.mSection == SSymbol::kUndefined) {
        missing.push_back(symbol.mName);
      } else {
        defined.insert(symbol.mName);
      }
    }
  };

  bool hasEntry = false;
  for (const SObject& object : objects) {
    collect(object);
    hasEntry |= std::ranges::contains(object.mSections, ESection::Entry, &SSection::mKind);
  }

  if (!hasEntry) {
    missing.push_back("_start");
  }
  while (!missing.empty()) {
    const std::string name = std::move(missing.back());
    missing.pop_back();
    for (CLibrary& library : libraries) {
      if (defined.contains(name)) {
        break;
      }

      auto object = library.Take(name);
      if (!object) {
        return object.takeError();
      }

      if (*object) {
        collect(**object);
        objects.push_back(std::move(**object));
      }
    }
  }

  return llvm::Error::success();
}

llvm::Error UpdateLibrary(const std::string& path, const std::vector< std::string >& objects) {
  std::vector< llvm::NewArchiveMember > members;
  std::unique_ptr< llvm::MemoryBuffer > file;
  std::unique_ptr< Archive > archive;
  if (llvm::sys::fs::exists(path)) {
    auto contents = llvm::MemoryBuffer::getFile(path);
    if (!contents) {
      return llvm::createStringError(path + ": " + contents.getError().message());
    }

    file = std::move(*contents);
    auto old = Archive::create(file->getMemBufferRef());
    if (!old) {
      return Error(path, old.takeError());
    }

    archive = std::move(*old);
    llvm::Error error = ForEachMember(*archive, [&](const Archive::Child& child) -> llvm::Error {
      auto member = llvm::NewArchiveMember::getOldMember(child, true);
      if (!member) {
        return Error(path, member.takeError());
      }

      members.push_back(std::move(*member));
      return llvm::Error::success();
    });

    if (error) {
      return error;
    }
  } else if (objects.empty()) {
    return llvm::createStringError(path + ": there is no such file");
  }

  for (const std::string& object : objects) {
    if (auto readable = ReadObject(object); !readable) { // nothing else belongs in there
      return readable.takeError();
    }

    auto member = llvm::NewArchiveMember::getFile(object, true);
    if (!member) {
      return Error(object, member.takeError());
    }

    member->MemberName = llvm::sys::path::filename(object);
    const auto old =
        std::ranges::find(members, member->MemberName, &llvm::NewArchiveMember::MemberName);
    if (old != members.end()) {
      *old = std::move(*member);
    } else {
      members.push_back(std::move(*member));
    }
  }

  if (llvm::Error error = llvm::writeArchive(path, members, llvm::SymtabWritingMode::NormalSymtab,
                                             Archive::K_GNU, true, false, std::move(file))) {
    return Error(path, std::move(error));
  }

  return llvm::Error::success();
}

llvm::Expected< std::vector< std::string > > ListLibrary(const std::string& path) {
  auto library = llvm::MemoryBuffer::getFile(path);
  if (!library) {
    return llvm::createStringError(path + ": " + library.getError().message());
  }

  auto archive = Archive::create((*library)->getMemBufferRef());
  if (!archive) {
    return Error(path, archive.takeError());
  }

  std::vector< std::string > names;
  llvm::Error error = ForEachMember(**archive, [&](const Archive::Child& member) -> llvm::Error {
    auto name = member.getName();
    if (!name) {
      return Error(path, name.takeError());
    }

    names.push_back(name->str());
    return llvm::Error::success();
  });

  if (error) {
    return error;
  }

  return names;
}

} // namespace dsp
