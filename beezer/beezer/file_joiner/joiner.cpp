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

#include <algorithm>
#include <beezer/file_joiner/joiner.hpp>

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Node.h>
#include <OS.h>
#include <fs_attr.h>
#include <libbeezer/shared.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace beezer_app {

std::vector<std::string> chunk_paths(const char* first_chunk_path_str,
                                     const char* separator,
                                     BString* base_name_out) {
  // The first piece's name is "<base><separator><number>"; the next ones count
  // up with as many digits, as long as they are there
  std::vector<std::string> paths;
  BString first_chunk_path = first_chunk_path_str;
  int32 index = first_chunk_path.FindLast('/');
  int32 index2 = first_chunk_path.FindLast(separator);
  if (separator[0] == '\0' || index2 <= 0 || index2 < index) {
    return paths;
  }

  BString dir_string;
  first_chunk_path.CopyInto(dir_string, 0, index);
  BString base_name;
  first_chunk_path.CopyInto(base_name, index + 1, index2 - 1 - index);
  BString number_string;
  first_chunk_path.CopyInto(number_string,
                            index2 + static_cast<int32>(strlen(separator)),
                            first_chunk_path.Length() - index2);
  if (base_name_out != nullptr) {
    *base_name_out = base_name;
  }

  int width = number_string.Length();
  int start = atoi(
      number_string.String());  // start from the number they choose eg 2 or 3
  BDirectory dir(dir_string.String());
  for (int number = start;; number++) {
    BString cur_file_name;
    cur_file_name.SetToFormat("%s%s%0*d", base_name.String(), separator, width,
                              number);
    BEntry chunk_entry;
    if (dir.FindEntry(cur_file_name.String(), &chunk_entry, false) != B_OK) {
      break;
    }
    BString path = dir_string;
    path << "/" << cur_file_name;
    paths.emplace_back(path.String());
  }
  return paths;
}

status_t join_file(const char* first_chunk_path_str, const char* output_dir,
                   const char* separator, BMessenger* progress,
                   const volatile bool* cancel) {
  BString base_name;
  std::vector<std::string> chunks =
      chunk_paths(first_chunk_path_str, separator, &base_name);
  if (chunks.empty()) {
    return BZR_ERROR;
  }

  // Initialize output file
  BString output_file_path = output_dir;
  output_file_path << "/" << base_name;
  BFile dest_file;
  if (dest_file.SetTo(output_file_path.String(),
                      B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE) != B_OK) {
    return BZR_ERROR;
  }

  // Determine buffer size used for copying file -- this is not inside the loop
  // because all files being joined are of the same size
  struct stat src_stat;
  BFile first_chunk(first_chunk_path_str, B_READ_ONLY);
  first_chunk.GetStat(&src_stat);
  const size_t min_buffer_size = 1024UL * 128UL;
  const size_t max_buffer_size = 1024UL * 1024UL;
  size_t buf_size = min_buffer_size;
  if (std::cmp_less(buf_size, src_stat.st_size)) {
    // File is bigger than buffer size; find an optimal buffer size for copying
    system_info sys_info;
    get_system_info(&sys_info);
    auto free_size = static_cast<size_t>(
        (sys_info.max_pages - sys_info.used_pages) * B_PAGE_SIZE);
    buf_size = free_size / 4;                // take 1/4 of RAM max
    buf_size -= buf_size % (16UL * 1024UL);  // Round to 16 KB boundaries
    buf_size = std::clamp(buf_size, min_buffer_size, max_buffer_size);
  }

  // NewGUI port: the pieces are read from their own folder (Haiku's version
  // looked for all but the first in the output folder), the buffer is freed on
  // every way out
  std::vector<char> buffer(buf_size);
  off_t write_position = 0;
  for (const std::string& chunk_path : chunks) {
    BFile src_file(chunk_path.c_str(), B_READ_ONLY);
    if (src_file.InitCheck() != B_OK) {
      return BZR_ERROR;
    }

    BString chunk_name = chunk_path.substr(chunk_path.rfind('/') + 1).c_str();
    for (;;) {
      if ((cancel != nullptr) && *cancel) {
        dest_file.Unset();
        BEntry(output_file_path.String()).Remove();
        return BZR_CANCEL;
      }

      ssize_t bytes = src_file.Read(buffer.data(), buf_size);
      if (bytes <= 0) {
        break;
      }

      ssize_t result =
          dest_file.WriteAt(write_position, buffer.data(), (size_t)bytes);
      if (progress != nullptr) {
        BMessage update_message(BZR_UPDATE_PROGRESS);
        BMessage reply('DUMB');
        (void)update_message.AddString("text", chunk_name.String());
        (void)update_message.AddFloat("delta", (float)result);
        (void)progress->SendMessage(update_message, &reply);
      }

      if (result != bytes) {
        return BZR_ERROR;
      }
      write_position += bytes;
    }
  }

  // Copy attributes from first chunk to joint file
  join_copy_attributes(&first_chunk, &dest_file, buffer.data(), buf_size);
  dest_file.Unset();
  return BZR_DONE;
}

void join_copy_attributes(BNode* src_node, BNode* dest_node, void* buffer,
                          size_t buf_size) {
  src_node->RewindAttrs();
  std::array<char, 256> name{};
  while (src_node->GetNextAttrName(name.data()) == B_OK) {
    attr_info info;
    if (src_node->GetAttrInfo(name.data(), &info) != B_OK) {
      continue;
    }

    ssize_t bytes;
    auto num_to_read = (ssize_t)info.size;
    for (off_t offset = 0; num_to_read > 0; offset += bytes) {
      auto chunk_size = (size_t)num_to_read;
      chunk_size = std::min(chunk_size, buf_size);

      bytes = src_node->ReadAttr(name.data(), info.type, offset, buffer,
                                 chunk_size);
      if (bytes <= 0) {
        break;
      }

      dest_node->WriteAttr(name.data(), info.type, offset, buffer,
                           (size_t)bytes);
      num_to_read -= bytes;
    }
  }
}

void find_chunks(const char* first_chunk_path_str, const char* separator,
                 int32& file_count, off_t& total_size,
                 const volatile bool* cancel) {
  for (const std::string& path : chunk_paths(first_chunk_path_str, separator)) {
    if ((cancel != nullptr) && *cancel) {
      break;
    }

    off_t size = 0;
    BEntry(path.c_str()).GetSize(&size);
    file_count++;
    total_size += size;
  }
}

}  // namespace beezer_app
