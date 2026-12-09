/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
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

#include <libbeezer/hash_table.hpp>

#include <libbeezer/list_entry.hpp>

#include <List.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/Message.hpp>

#include <cstddef>
#include <cstring>

namespace beezer {

HashEntry::HashEntry() {
  path_str = nullptr;

  clv_item = nullptr;
  m_next = nullptr;
}

HashEntry::~HashEntry() {
  delete[] path_str;

  // m_clvItem will be deleted by MainWindow
}

HashTable::HashTable(int32 size_of_table) {
  table_size_ = size_of_table;
  table_ = new HashEntry*[static_cast<size_t>(table_size_)];
  item_count_ = 0L;

  initialize_table();
}

HashTable::~HashTable() { delete_table(); }

int32 HashTable::optimal_size(int32 min_size) {
  // Static function that returns an optimal prime-size given a desired size
  for (const int32 table_size : table_sizes) {
    if (table_size >= min_size) {
      return table_size;
    }
  }

  return 0;
}

void HashTable::initialize_table() {
  // Very important we initialize NULL (zero) pointers so our "for" loops works
  memset((void*)table_, 0,
         static_cast<size_t>(table_size_) * sizeof(HashEntry*));
  last_added_entry_ = nullptr;
  last_found_entry_ = nullptr;
}

void HashTable::delete_table() {
  // Delete all the hash table elements
  for (int64 bucket = 0LL; bucket < table_size_; bucket++) {
    for (HashEntry* element = table_[bucket]; element != nullptr;) {
      // Don't simply delete element as we will lose it's m_next field, store
      // m_next then delete
      HashEntry* next = element->m_next;

      // Reset cached entries
      reset_cache(element);
      delete element;
      element = next;
    }
  }

  item_count_ = 0L;
  delete[] table_;
}

int32 HashTable::count_items() const { return item_count_; }

int32 HashTable::hash(const char* str) const {
  // Hash function that is used to divides strings into "m_tableSize" buckets
  unsigned int h = 0;
  while (*str != 0) {
    h = (h << 1) ^ static_cast<unsigned char>(*str++);
  }

  return static_cast<int32>(h % static_cast<unsigned int>(table_size_));
}

HashEntry* HashTable::force_insert(const char* str, bool copy_input) {
  // Never check if str exists already in the hashtable, simply insert what's
  // given
  const int32 hash_value = hash(str);
  auto* bucket = new HashEntry();
  if (copy_input) {
    bucket->path_str = new char[strlen(str) + 1];
    strcpy(const_cast<char*>(bucket->path_str), str);
  } else {
    bucket->path_str = str;
  }

  last_added_entry_ = bucket;

  bucket->m_next = table_[hash_value];
  table_[hash_value] = bucket;
  item_count_++;

  return bucket;
}

HashEntry* HashTable::look_up(const char* str, bool insert, bool* was_found,
                              bool copy_input) {
  const int32 hash_value = hash(str);
  HashEntry* bucket = nullptr;
  if (was_found != nullptr) {
    *was_found = false;
  }

  // Lookup node in table
  for (bucket = table_[hash_value]; bucket != nullptr;
       bucket = bucket->m_next) {
    if (strcmp(bucket->path_str, str) == 0) {
      if (was_found != nullptr) {
        *was_found = true;
      }

      return bucket;
    }
  }

  // "str" is not found, if insert is needed then add it to the table
  if (!insert) {
    return nullptr;
  }

  return force_insert(str, copy_input);
}

int32 HashTable::find_under(BMessage* message, const char* field_name,
                            const char* directory_path, BList* file_list,
                            BList* folder_list) {
  // Add all hashitems which is under the specified directoryPath,
  // eg: if directory path is be/book, then add be/book/* (everything under it)
  // Could be an expensive operation since entire table is scanned
  int32 count = 0L;
  (void)message->AddString(field_name, directory_path);
  count++;
  for (int64 bucket = 0LL; bucket < table_size_; bucket++) {
    for (HashEntry* element = table_[bucket]; element != nullptr;) {
      const BString buf = element->path_str;
      if (buf.FindFirst(directory_path) >= 0L) {
        BString buf = element->path_str;
        buf.ReplaceAll("*", "\\*");
        // Don't add filenames - this is because tar will get stuck up when
        // there are duplicate entries (same filenames) as samenames must be
        // supplied to tar only once
        // message->AddString (fieldName, buf.String());
        // count++;
        if (element->clv_item->is_super_item()) {
          folder_list->AddItem((void*)element->clv_item);
        } else {
          file_list->AddItem((void*)element->clv_item);
        }
      }

      element = element->m_next;
    }
  }
  return count;
}

bool HashTable::is_found(const char* str) {
  // Just find if "str" is found, don't add
  bool is_found;
  look_up(str, false, &is_found, false);

  return is_found;
}

HashEntry* HashTable::find(const char* str) {
  // Cached find - performance gain
  if (last_found_entry_ != nullptr) {
    if (strcmp(last_found_entry_->path_str, str) == 0) {
      return last_found_entry_;
    }
  }

  // Cache result of current find, return what is found
  last_found_entry_ = look_up(const_cast<char*>(str), false, nullptr, false);
  return last_found_entry_;
}

HashEntry* HashTable::insert(char* str, bool* was_found, bool copy_item) {
  return look_up(str, true, was_found, copy_item);
}

bool HashTable::remove(HashEntry* entry) {
  // Delete the given entry without destroying links
  return remove((char*)entry->path_str);
}

bool HashTable::remove(char* str) {
  // Find the item with the given "str" & remove not destroying the links
  // between the elements
  HashEntry* target_element = nullptr;
  HashEntry* prev_element = nullptr;
  const int32 hash_value = hash(str);

  for (target_element = table_[hash_value]; target_element != nullptr;
       target_element = target_element->m_next) {
    if (strcmp(target_element->path_str, str) == 0) {
      // If there is a prev element connect it to the next one, else make next
      // element as top of bucket
      if (prev_element != nullptr) {
        prev_element->m_next = target_element->m_next;
      } else {
        table_[hash_value] = target_element->m_next;
      }

      // Reset cached entries -- very important
      reset_cache(target_element);
      delete target_element;
      target_element = nullptr;

      item_count_--;
      return true;
    }
    // prevElement = m_table[hashValue];
    prev_element = target_element;  // bug-fix
  }

  return false;
}

HashEntry* HashTable::last_added_entry() const { return last_added_entry_; }

HashEntry* HashTable::item_at(int32 bucket) const { return table_[bucket]; }

int32 HashTable::table_size() const { return table_size_; }

void HashTable::reset_cache(HashEntry* element) {
  if (element == last_added_entry_) {
    last_added_entry_ = nullptr;
  }
  if (element == last_found_entry_) {
    last_found_entry_ = nullptr;
  }
}

}  // namespace beezer
