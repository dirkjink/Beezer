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

#include <libbeezer/app_utils.hpp>

#include <String.h>
#include <SupportDefs.h>

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>

namespace beezer {

// Global object declares

BString string_from_bytes(int64 v) {
  // Hacked from BeShare with minor changes -- many thanks to Jeremy Freisner,
  // Don't bother about holding calculated constants for 1024*1024.. etc. as it
  // will be optimized by the compiler
  BString str;
  if (v > -1) {
    std::array<char, 50> buf{};
    if (v > (1024LL * 1024LL * 1024LL * 1024LL)) {
      sprintf(buf.data(), "%.2f TiB",
              ((double)v) / (1024LL * 1024LL * 1024LL * 1024LL));
    } else if (v > (1024LL * 1024LL * 1024LL)) {
      sprintf(buf.data(), "%.2f GiB", ((double)v) / (1024LL * 1024LL * 1024LL));
    } else if (v > (1024LL * 1024LL)) {
      sprintf(buf.data(), "%.2f MiB", ((double)v) / (1024LL * 1024LL));
    } else if (v > (1024LL)) {
      sprintf(buf.data(), "%.2f KiB", ((double)v) / 1024LL);
    } else {
      sprintf(buf.data(), "%lld bytes", (long long)v);
    }

    str = buf.data();
  } else {
    str = "-";
  }

  return str;
}

int32 last_occurrence(const char* str, char what_char) {
  // Move "str" to the last occurrence of "whatChar" also count and return
  // number of occurrences
  int32 count = 0L;
  while (*str != 0) {
    if (*str == what_char) {
      count++;
    }

    str++;
  }

  return count;
}

int32 count_chars_in_front(const char* str, char what_char) {
  // Simply count "whatChar"s in the beginning of "str" without modifying "str"
  // pointer
  int32 count = 0;
  while (str[count] == what_char) {
    count++;
  }

  return count;
}

const char* final_path_component(const char* path) {
  // Return the final path component be it a file or folder
  // Archivers like zip etc will use this function to spit out either the final
  // dir name or the final file name - LeafFromPath will return ONLY final
  // filename from a path and will return "" if the path is a folder, whereas
  // this function will return the final folder name even if the path is a
  // folder and NOT "" We do NOT change leaf_from_path() as archiver.cpp uses
  // LeafFromPath in its critical fill_lists() function Only problem is this
  // function will return directory names with a trailing slash We don't want to
  // waste time by removing the trailing slash, if it was a leading slash we can
  // simply increment the pointer, but removing a trailing slash involves making
  // copy of the path that is being returned, then manipulating it, we avoid
  // that for sake of speed.
  auto len = static_cast<int32>(strlen(path));

  // NewGUI port: not before the start of an empty path
  if (len > 0 && path[len - 1] == '/') {
    len--;
  }

  while (len > 0) {
    if (path[--len] == '/') {
      break;
    }
  }

  const char* leaf_str = path;
  leaf_str += len > 0 ? ++len : len;

  return leaf_str;
}

const char* leaf_from_path(const char* path) {
  // Return the filename (pointer to where filename starts rather) from a full
  // path string
  auto len = static_cast<int32>(strlen(path));

  while (len > 0) {
    if (path[--len] == '/') {
      break;
    }
  }

  const char* leaf_str = path;
  leaf_str +=
      len > 0 ? ++len : len;  // Workaround for no slashes ie root directory

  return leaf_str;
}

char* parent_path(const char* path_str, bool truncate_slash) {
  // Returns the parent path given a path,
  // e.g: "be/book" is passed, "be" will be returned
  //      if, "dir" is passed then "" will be returned and NOT NULL!
  auto parent_len = static_cast<int32>(strlen(path_str) -
                                       strlen(final_path_component(path_str)));
  char* parent = nullptr;
  if (parent_len > 0) {
    parent = static_cast<char*>(malloc(static_cast<size_t>(parent_len) + 1));
    if (path_str[parent_len - 1] == '/' && truncate_slash) {
      parent_len--;
    }
    strncpy(parent, path_str, static_cast<size_t>(parent_len));
  } else {
    parent = static_cast<char*>(malloc(1));
  }

  parent[parent_len] = 0;
  return parent;
}

std::optional<std::string> extension(const char* file_name, int ext_len) {
  // Return the extension in lowercase, without '.' in front. Only a dot among
  // the last extLen + 1 characters counts, as before; the extension is at most
  // extLen characters long. NewGUI port: Haiku's version read before the name
  // when it had no dot, and extLen characters after the dot even when the name
  // ended earlier ("b.c"); it also leaked its buffer when there was no
  // extension
  auto len = static_cast<int32>(strlen(file_name));
  int32 dot = -1;
  for (int32 i = len - 1; i >= 0 && i >= len - ext_len - 1; i--) {
    if (file_name[i] == '.') {
      dot = i;
      break;
    }
  }

  if (dot < 0) {
    return std::nullopt;
  }

  std::string m;
  for (int32 i = 0; i < ext_len && file_name[dot + 1 + i] != '\0'; i++) {
    m += static_cast<char>(
        tolower(static_cast<unsigned char>(file_name[dot + 1 + i])));
  }
  return m;
}

BString supress_wildcards(const char* str) {
  BString s = str;
  s.ReplaceAll("[", "\\[");
  s.ReplaceAll("*", "\\*");
  return s;
}

BString supress_wildcard_set(const char* str) {
  BString s = str;
  s.ReplaceAll("[", "\\[");
  return s;
}

}  // namespace beezer
