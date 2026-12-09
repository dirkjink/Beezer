/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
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

#include <libbeezer/archive_entry.hpp>

#include <libbeezer/app_utils.hpp>

#include <SupportDefs.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <format>

#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()

namespace beezer {

ArchiveEntry::ArchiveEntry()
    // Haiku's version left the members uninitialized, which the destructor then
    // freed
    : is_dir(false),
      time_value(0),
      name_str(nullptr),
      path_str(nullptr),
      size_str(nullptr),
      packed_str(nullptr),
      ratio_str(nullptr),
      date_str(nullptr),
      method_str(nullptr),
      crc_str(nullptr),
      dir_str(nullptr) {}

ArchiveEntry::ArchiveEntry(bool dir, const char* path, const char* size,
                           const char* packed, const char* date,
                           time_t timestamp, const char* method,
                           const char* crc)
    : is_dir(dir),
      name_str(strdup(leaf_from_path(path))),
      path_str(strdup(path)),
      dir_str(nullptr) {
  // Never call FinalPathComponent here - only use
  // leaf_from_path() bug fixed

  // Get path of parent directory
  auto len = static_cast<int32>(strlen(path) - strlen(name_str));
  if (len > 0) {
    dir_str = static_cast<char*>(malloc(static_cast<size_t>(len) + 1));
    strncpy(dir_str, path, static_cast<size_t>(len));
    dir_str[len] = 0;
  }

  date_str = strdup(date);
  time_value = timestamp;
  size_str = strdup(size);
  packed_str = strdup(packed);

  ratio_str = static_cast<char*>(malloc(8));
  recalculate_ratio();

  if (method != nullptr) {
    method_str = strdup(method);
  } else {
    method_str = nullptr;
  }

  if (crc != nullptr) {
    crc_str = strdup(crc);
  } else {
    crc_str = nullptr;
  }
}

ArchiveEntry::~ArchiveEntry() {
  if (name_str != nullptr) {
    free(name_str);
  }
  if (path_str != nullptr) {
    free(path_str);
  }
  if (dir_str != nullptr) {
    free(dir_str);
  }
  if (size_str != nullptr) {
    free(size_str);
  }
  if (packed_str != nullptr) {
    free(packed_str);
  }
  if (ratio_str != nullptr) {
    free(ratio_str);
  }
  if (date_str != nullptr) {
    free(date_str);
  }
  if (method_str != nullptr) {
    free(method_str);
  }
  if (crc_str != nullptr) {
    free(crc_str);
  }
}

void ArchiveEntry::recalculate_ratio() const {
  auto ratio = static_cast<float>(100 * (atof(size_str) - atof(packed_str)));
  if (ratio >
      0) {  // to prevent 0 bytes 0 packed files (like those in BeBookmarks.zip)
    ratio = static_cast<float>(ratio / atof(size_str));
  } else if (ratio < 0) {
    ratio = 0;
  }

  // NewGUI port: never more than the 8 bytes of m_ratioStr
  *std::format_to_n(ratio_str, 7, "{:.1f}%", ratio).out = '\0';
}

}  // namespace beezer
