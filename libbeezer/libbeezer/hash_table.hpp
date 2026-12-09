/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <libbeezer/export.hpp>
#include <libbeezer/newgui.hpp>

#include <SupportDefs.h>

#include <array>

class BList;

namespace beezer {

class ListEntry;

//! The sizes of a HashTable: prime numbers, ending with 0.
const auto table_sizes = std::to_array<int32>(
    {1021,      1597,      2039,      4093,     8191,     16381,
     32749,     65521,     131071,    262139,   524287,   1048573,
     2097143,   4194301,   8388593,   16777213, 33554393, 67108859,
     134217689, 268435399, 536870909, 0});

/*!
        \brief A path in a HashTable, with the row of the archive's list that
   shows it.
*/
class LIBBEEZER_EXPORT HashEntry {
 public:
  HashEntry();
  //! Deletes the path (new[]), not the row: the window owns it.
  ~HashEntry();
  HashEntry(const HashEntry&) = delete;
  HashEntry& operator=(const HashEntry&) = delete;
  HashEntry(HashEntry&&) = delete;
  HashEntry& operator=(HashEntry&&) = delete;

  const char* path_str{nullptr};  //!< The path in the archive, owned (new[]).
  ListEntry* clv_item{
      nullptr};  //!< The row that shows the path; NULL until it has one.
  HashEntry* m_next{nullptr};  //!< The next entry of the same bucket.
};

/*!
        \brief The paths of an archive, files and folders, for finding them
   quickly.

        A chained hash table of a fixed number of buckets: OptimalSize() picks a
        prime from kTableSizes. An Archiver fills it in FillLists(), and the
        window finds the rows of the paths it gets back from an archive program.
        Find() remembers the last entry it found, which helps the readers, that
        look up the same folder for each of its files.
*/
class LIBBEEZER_EXPORT HashTable {
 public:
  //! A table of \a sizeOfTable buckets, see optimal_size().
  HashTable(int32 size_of_table);
  ~HashTable();
  HashTable(const HashTable&) = delete;
  HashTable& operator=(const HashTable&) = delete;
  HashTable(HashTable&&) = delete;
  HashTable& operator=(HashTable&&) = delete;

  //! Deletes every entry and the buckets; the table is unusable afterwards.
  void delete_table();
  //! Whether \a str is in the table.
  bool is_found(const char* str);
  //! Removes and deletes the entry; whether it was in the table.
  bool remove(HashEntry* entry);
  //! Removes and deletes the entry of \a str; whether there was one.
  bool remove(const char* str);
  //! The number of entries.
  [[nodiscard]] int32 count_items() const;
  //! The number of buckets.
  [[nodiscard]] int32 table_size() const;
  //! The entry of \a str, added if there was none. \a wasFound tells which;
  //! with
  //! \a copyInput false the table takes \a str (new[]) instead of copying it,
  //! if it adds it.
  HashEntry* insert(const char* str, bool* was_found = nullptr,
                    bool copy_item = true);
  //! The entry of \a str, or NULL.
  HashEntry* find(const char* str);
  //! The first entry of bucket \a bucket (0 to table_size() - 1), or NULL; the
  //! others follow through HashEntry::m_next.
  [[nodiscard]] HashEntry* item_at(int32 bucket) const;
  //! The entry Insert() or force_insert() added last, or NULL if it was deleted
  //! since.
  [[nodiscard]] HashEntry* last_added_entry() const;
  //! Adds an entry for \a str whether the table has one or not (for archives
  //! that hold a path more than once); \a copyInput as for Insert().
  HashEntry* force_insert(const char* str, bool copy_input = true);
  //! Adds \a directoryPath to the field \a fieldName of \a message, and the
  //! rows of every entry whose path contains it to \a folderList (folders) or
  //! \a fileList (files). Returns the number of strings added to the message.
  int32 find_under(BMessage* message, const char* field_name,
                   const char* directory_path, BList* file_list,
                   BList* folder_list);
  //! The smallest size of kTableSizes that is at least \a minSize, or 0 for
  //! more.
  static int32 optimal_size(int32 min_size);

 protected:
  //! The entry of \a str; added if \a insert, see Insert().
  HashEntry* look_up(const char* str, bool insert, bool* was_found = nullptr,
                     bool copy_input = true);
  //! The bucket of \a str.
  int32 hash(const char* str) const;
  //! Empties the buckets.
  void initialize_table();
  //! Forgets \a element as the last added or found entry, before it is deleted.
  void reset_cache(HashEntry* element);

  int32 table_size_,    //!< The number of buckets.
      item_count_{0L};  //!< The number of entries.

  HashEntry **table_,        //!< The buckets.
      *last_added_entry_{},  //!< See last_added_entry().
      *last_found_entry_{};  //!< The last entry Find() found.
};

}  // namespace beezer
