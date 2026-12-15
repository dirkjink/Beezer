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

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <memory>
#include <source_location>
#include <span>

#include <stdio.h>
#include <stdlib.h>

namespace beezer::details {

// Checks an invariant inside a fuzz target: a broken one aborts, a finding
// for libFuzzer and a failed test in the regression build.
inline void fuzz_check(
    bool holds, std::source_location where = std::source_location::current()) {
  if (!holds) {
    std::fputs(std::format("{}:{}: fuzz invariant failed\n", where.file_name(),
                           where.line())
                   .c_str(),
               stderr);
    std::abort();
  }
}

// The input as a stream the readers take; nullptr if it cannot be opened.
inline std::unique_ptr<FILE, int (*)(FILE*)> open_output(
    std::span<const std::uint8_t> data) {
  // fmemopen() reads from the buffer; an empty input gets a buffer of its own.
  // It takes the buffer as void* also for reading, which changes nothing.
  static char empty = '\0';
  void* buffer =
      data.empty()
          ? static_cast<void*>(&empty)
          // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): see above
          : const_cast<std::uint8_t*>(data.data());
  return {fmemopen(buffer, data.size(), "r"), &fclose};
}

// The archiver's listing after a reader: each entry has a path, and its name
// is the last part of that path.
template <typename ArchiverType>
class ArchiverProbe : public ArchiverType {
 public:
  void check_entries() const {
    for (int32 i = 0; i < this->entries_list_.CountItems(); i++) {
      const auto* entry =
          static_cast<const ArchiveEntry*>(this->entries_list_.ItemAt(i));
      fuzz_check(entry != nullptr);
      fuzz_check(entry->path_str != nullptr);
      fuzz_check(entry->name_str != nullptr);
      fuzz_check(strstr(entry->path_str, entry->name_str) != nullptr);
    }
  }

  // The tree of the archive window, as Beezer builds it from the listing: every
  // file and folder has a row with its full path, a folder's row is a super
  // item. The rows are the caller's.
  void fill_and_check_lists() {
    BList file_rows;
    BList folder_rows;
    this->fill_lists(&file_rows, &folder_rows);
    BList* files = nullptr;
    BList* folders = nullptr;
    this->get_lists(files, folders);
    for (BList* list : {files, folders}) {
      for (int32 i = 0; i < list->CountItems(); i++) {
        auto* entry = static_cast<HashEntry*>(list->ItemAt(i));
        fuzz_check(entry != nullptr);
        ListEntry* row = entry->clv_item;
        if (row == nullptr) {
          continue;
        }
        fuzz_check(row->full_path.String() != nullptr);
        fuzz_check(row->is_super_item() == (list == folders));
        entry->clv_item = nullptr;
        delete row;
      }
    }
  }
};

// What a reader may produce besides the listing: the output of a test or
// a deletion (new[]), the paths of added files.
struct ReaderResults {
  char* output = nullptr;
  BMessage added_paths;
  volatile bool cancel = false;

  ReaderResults() = default;
  ~ReaderResults() { delete[] output; }
  ReaderResults(const ReaderResults&) = delete;
  ReaderResults& operator=(const ReaderResults&) = delete;
  ReaderResults(ReaderResults&&) = delete;
  ReaderResults& operator=(ReaderResults&&) = delete;
};

}  // namespace beezer::details
