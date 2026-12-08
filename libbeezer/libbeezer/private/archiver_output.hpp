/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

// What the fuzz targets of the archivers share: Beezer reads the output of
// the archive programs (unzip, tar, 7za, lha, unrar ...), and that output
// carries what an archive from anywhere holds - names, sizes, dates,
// comments. A target feeds arbitrary bytes to one of an archiver's readers as
// if a program had printed them.

#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/hash_table.hpp>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/private/fuzz_target.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

#include <stdio.h>
#include <stdlib.h>

namespace beezer_test {

// The input as a stream the readers take; nullptr if it cannot be opened.
inline std::unique_ptr<FILE, int (*)(FILE*)> OpenOutput(
    std::span<const std::uint8_t> data) {
  // fmemopen() reads from the buffer; an empty input gets a buffer of its own
  static char empty = '\0';
  void* buffer = data.empty() ? static_cast<void*>(&empty)
                              : const_cast<std::uint8_t*>(data.data());
  return {fmemopen(buffer, data.size(), "r"), &fclose};
}

// The archiver's listing after a reader: each entry has a path, and its name
// is the last part of that path.
template <typename ArchiverType>
class ArchiverProbe : public ArchiverType {
 public:
  void CheckEntries() const {
    for (int32 i = 0; i < this->m_entriesList.CountItems(); i++) {
      const ArchiveEntry* entry =
          static_cast<const ArchiveEntry*>(this->m_entriesList.ItemAt(i));
      BEEZER_FUZZ_CHECK(entry != nullptr);
      BEEZER_FUZZ_CHECK(entry->m_pathStr != nullptr);
      BEEZER_FUZZ_CHECK(entry->m_nameStr != nullptr);
      BEEZER_FUZZ_CHECK(strstr(entry->m_pathStr, entry->m_nameStr) != nullptr);
    }
  }

  // The tree of the archive window, as Beezer builds it from the listing: every
  // file and folder has a row with its full path, a folder's row is a super
  // item. The rows are the caller's.
  void FillAndCheckLists() {
    BList fileRows, folderRows;
    this->FillLists(&fileRows, &folderRows);
    BList* files;
    BList* folders;
    this->GetLists(files, folders);
    for (BList* list : {files, folders}) {
      for (int32 i = 0; i < list->CountItems(); i++) {
        HashEntry* entry = static_cast<HashEntry*>(list->ItemAt(i));
        BEEZER_FUZZ_CHECK(entry != nullptr);
        ListEntry* row = entry->m_clvItem;
        if (row == nullptr) {
          continue;
        }
        BEEZER_FUZZ_CHECK(row->m_fullPath.String() != nullptr);
        BEEZER_FUZZ_CHECK(row->IsSuperItem() == (list == folders));
        entry->m_clvItem = nullptr;
        delete row;
      }
    }
  }
};

// What a reader may produce besides the listing: the output of a test or
// a deletion (new[]), the paths of added files.
struct ReaderResults {
  char* output = nullptr;
  BMessage addedPaths;
  volatile bool cancel = false;

  ~ReaderResults() { delete[] output; }
};

}  // namespace beezer_test
