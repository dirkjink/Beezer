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

#include <beezer/fs_utils/fs_utils.hpp>

#include <Debug.h>
#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <File.h>
#include <FindDirectory.h>
#include <Node.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <SymLink.h>
#include <fs_attr.h>
#include <libbeezer/newgui.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/Autolock.hpp>
#include <libngui/Locker.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <system_error>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's mkdtemp()
#include <sys/param.h>
#include <unistd.h>

namespace beezer_app {

using StatStruct = struct stat;

namespace {

// Serializes the operations on files and folders
BLocker& fs_utils_locker() {
  static BLocker locker("_fs_utils_lock");
  return locker;
}

}  // namespace

// The recursion follows the folder tree: a stack in its place would have to
// keep the read position of each folder, which a BDirectory loses when copied
// NOLINTNEXTLINE(misc-no-recursion)
status_t copy_directory(BEntry* src_dir, BDirectory* dest_dir,
                        BMessenger* progress, volatile bool* cancel) {
  const BAutolock auto_locker(&fs_utils_locker());
  if (!auto_locker.IsLocked()) {
    return B_ERROR;
  }

  // Create sub-directory (further on will copy into subDir -- see loop below)
  std::array<char, B_FILE_NAME_LENGTH> sub_dir_leaf{};
  src_dir->GetName(sub_dir_leaf.data());
  BDirectory sub_dir;

  // If there already exists a folder under the name of subDirLeaf, then use it
  dest_dir->CreateDirectory(sub_dir_leaf.data(), &sub_dir);
  sub_dir.SetTo(dest_dir, sub_dir_leaf.data());
  if (sub_dir.InitCheck() !=
      B_OK) {        // a file with the subDirLeaf name exists, don't bother
    return B_ERROR;  // clobbering it, just quit we have already overcome
                     // possibility of
  }
  // a folder with the subDirLeaf name existing, don't bother anymore

  // Copies the attributes of source-directory (in-case of custom icon'd-folders
  // etc) to the copy (NewGUI port: Haiku's version wrote them on dest_dir, the
  // folder the copy goes into)
  BNode src_node(src_dir);
  BEntry sub_dir_entry;
  sub_dir.GetEntry(&sub_dir_entry);
  BNode sub_dir_node(&sub_dir_entry);
  std::vector<char> buffer(1024UL * 128UL);
  copy_attributes(&src_node, &sub_dir_node, buffer.data(), buffer.size());

  BDirectory dir(src_dir);
  BEntry entry;
  status_t exit_code = bzr_done;
  while (dir.GetNextEntry(&entry, false) == B_OK) {
    if (*cancel) {
      return bzr_cancel;
    }

    if (!entry.IsDirectory()) {
      exit_code = copy_file(&entry, &sub_dir, progress, cancel);
    } else {
      exit_code = copy_directory(&entry, &sub_dir, progress, cancel);
    }
  }

  return exit_code;
}

void get_directory_info(BEntry* src_dir, int32& file_count, int32& folder_count,
                        off_t& total_size, const volatile bool* cancel) {
  const BAutolock auto_locker(&fs_utils_locker());
  if (!auto_locker.IsLocked()) {
    return;
  }

  if ((cancel != nullptr) &&
      *cancel) {  // check for cancel again for finer granularity
    return;
  }

  // The fileCount, folderCount, totalSize must be initialized to zero by the
  // caller; the folders still to count wait in a list (in place of a
  // recursion)
  std::vector<BEntry> folders{*src_dir};
  while (!folders.empty()) {
    BDirectory dir(&folders.back());
    folders.pop_back();
    folder_count++;
    BEntry entry;
    while (dir.GetNextEntry(&entry, false) == B_OK) {
      if ((cancel != nullptr) && *cancel) {
        return;
      }

      if (!entry.IsDirectory()) {
        off_t size = 0;
        entry.GetSize(&size);
        file_count++;
        total_size += size;
      } else {
        folders.push_back(entry);
      }
    }
  }
}

void remove_directory(BDirectory* dir) {
  const BAutolock auto_locker(&fs_utils_locker());
  if (!auto_locker.IsLocked()) {
    return;
  }

  // Remove all entries in the given directory, (including all subdirs), and the
  // dir itself; symbolic links are removed, not followed (NewGUI port:
  // std::filesystem in place of Haiku's recursion)
  BEntry entry;
  if (dir->GetEntry(&entry) != B_OK) {
    return;
  }
  const BPath path(&entry);
  std::error_code error;
  std::filesystem::remove_all(path.Path(), error);
}

BString create_temp_directory(const char* prefix, BDirectory** created_dir,
                              bool create_now) {
  const BAutolock autolocker(&fs_utils_locker());
  if (!autolocker.IsLocked()) {
    return nullptr;
  }

  BString prefix_str = "bzr_";
  if (prefix != nullptr) {
    prefix_str << prefix << "_";
  }

  BPath tmp_path;
  find_directory(B_SYSTEM_TEMP_DIRECTORY, &tmp_path, true);

  // NewGUI port: mkdtemp() makes a directory with a unique name (Haiku's
  // version took a name from tempnam() and a random number, which glibc's
  // linker warns of)
  BString temp_dir_name = tmp_path.Path();
  temp_dir_name << "/" << prefix_str << "XXXXXX";
  char* name = temp_dir_name.LockBuffer(0);
  const bool made = mkdtemp(name) != nullptr;
  temp_dir_name.UnlockBuffer();
  if (!made) {
    return {};
  }

  if (create_now) {
    if (created_dir != nullptr) {
      *created_dir = new BDirectory(temp_dir_name.String());
    }
  } else {
    rmdir(temp_dir_name.String());
  }

  return temp_dir_name;
}

namespace {

// The size of the copy buffer for a file of file_size bytes: 128 KB, for a
// bigger file a quarter of the free memory in 16 KB steps, at most 1 MB
size_t copy_buffer_size(off_t file_size) {
  const size_t min_buffer_size = 1024UL * 128UL;
  const size_t max_buffer_size = 1024UL * 1024UL;
  if (!std::cmp_less(min_buffer_size, file_size)) {
    return min_buffer_size;
  }

  system_info sys_info;
  get_system_info(&sys_info);
  auto free_size = static_cast<size_t>(
      (sys_info.max_pages - sys_info.used_pages) * B_PAGE_SIZE);
  size_t buf_size = free_size / 4;         // take 1/4 of RAM max
  buf_size -= buf_size % (16UL * 1024UL);  // Round to 16 KB boundaries
  return std::clamp(buf_size, min_buffer_size, max_buffer_size);
}

// Tells the progress window, if any, of a step
void send_progress(BMessenger* progress, const char* text, float delta) {
  if (progress == nullptr) {
    return;
  }
  BMessage update_message(bzr_update_progress);
  BMessage reply('DUMB');
  (void)update_message.AddString("text", text);
  (void)update_message.AddFloat("delta", delta);
  (void)progress->SendMessage(update_message, &reply);
}

// Removes the entry name of dest_dir: the part of a canceled copy
void remove_entry(BDirectory* dest_dir, const char* name) {
  BEntry dest_entry;
  if (dest_dir->FindEntry(name, &dest_entry) == B_OK) {
    dest_entry.Remove();
  }
}

status_t copy_symlink(BEntry* src_entry, BDirectory* dest_dir,
                      const char* dest_leaf) {
  BSymLink src_link;
  BSymLink new_link;
  std::array<char, MAXPATHLEN> link_path{};
  src_link.SetTo(src_entry);
  src_link.ReadLink(link_path.data(), MAXPATHLEN - 1);
  if (dest_dir->CreateSymLink(dest_leaf, link_path.data(), &new_link) == B_OK) {
    return bzr_done;
  }
  return B_ERROR;
}

// Copies at most max_bytes from src_file's position into dest_file through
// buffer: B_OK at the end of src_file or after max_bytes, bzr_cancel when
// *cancel is set, B_ERROR when a write fails. With a progress window, each
// write is reported under progress_text.
status_t copy_data(BFile& src_file, BFile& dest_file, std::vector<char>& buffer,
                   uint64 max_bytes, BMessenger* progress,
                   const volatile bool* cancel,
                   const char* progress_text = nullptr) {
  uint64 bytes_written = 0;
  while (bytes_written < max_bytes) {
    if (cancel != nullptr && *cancel) {
      return bzr_cancel;
    }

    // The last read of a fragment takes only what the fragment still lacks
    const size_t chunk_size =
        std::min(max_bytes - bytes_written, static_cast<uint64>(buffer.size()));
    const auto bytes = src_file.Read(buffer.data(), chunk_size);
    if (bytes <= 0) {
      return B_OK;
    }
    const auto result =
        dest_file.Write(buffer.data(), static_cast<size_t>(bytes));
    send_progress(progress, progress_text, static_cast<float>(result));
    if (result != bytes) {
      return B_ERROR;
    }
    bytes_written += static_cast<uint64>(bytes);
  }
  return B_OK;
}

// Gives dest_file the permissions, owner, group and modification time of
// src_stat (NewGUI port: Linux has no creation time in struct stat, Haiku:
// st_crtime)
void copy_stat(BFile& dest_file, const StatStruct& src_stat) {
  dest_file.SetPermissions(src_stat.st_mode);
  dest_file.SetOwner(src_stat.st_uid);
  dest_file.SetGroup(src_stat.st_gid);
  dest_file.SetModificationTime(src_stat.st_mtime);
}

// The digits of the fragment numbers, for their alphabetical order: at least
// two (01, 02, 03 and not 1, 2, 3 for fewer than 10 fragments)
int number_width(uint16 fragment_count) {
  int width = 0;
  for (int count = fragment_count; count > 0; count /= 10) {
    width++;
  }
  return std::max(width, 2);
}

}  // namespace

status_t copy_file(BEntry* src_entry, BDirectory* dest_dir,
                   BMessenger* progress, const volatile bool* cancel) {
  const BAutolock auto_locker(&fs_utils_locker());
  if (!auto_locker.IsLocked()) {
    return B_ERROR;
  }

  std::array<char, B_FILE_NAME_LENGTH> dest_leaf{};
  src_entry->GetName(dest_leaf.data());
  send_progress(progress, dest_leaf.data(), 1.0F);

  if (src_entry->IsSymLink()) {
    return copy_symlink(src_entry, dest_dir, dest_leaf.data());
  }
  if (!src_entry->IsFile()) {
    return bzr_done;
  }

  StatStruct src_stat;
  BFile src_file(src_entry, B_READ_ONLY);
  src_file.GetStat(&src_stat);

  BFile dest_file;
  const status_t err = dest_file.SetTo(
      dest_dir, dest_leaf.data(), B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);
  if (err != B_OK) {
    return err;
  }

  std::vector<char> buffer(copy_buffer_size(src_stat.st_size));
  const status_t result =
      copy_data(src_file, dest_file, buffer, UINT64_MAX, nullptr, cancel);
  if (result == bzr_cancel) {
    dest_file.Unset();
    remove_entry(dest_dir, dest_leaf.data());
    return bzr_cancel;
  }
  if (result != B_OK) {
    return B_ERROR;
  }

  copy_attributes(&src_file, &dest_file, buffer.data(), buffer.size());
  copy_stat(dest_file, src_stat);
  return bzr_done;
}

void copy_attributes(BNode* src_node, BNode* dest_node, void* buffer,
                     size_t buf_size) {
  src_node->RewindAttrs();
  std::array<char, 256> name{};
  while (src_node->GetNextAttrName(name.data()) == B_OK) {
    attr_info info;
    if (src_node->GetAttrInfo(name.data(), &info) != B_OK) {
      continue;
    }

    off_t num_to_read = info.size;
    for (off_t offset = 0; num_to_read > 0;) {
      const size_t chunk_size =
          std::min(static_cast<size_t>(num_to_read), buf_size);
      const auto bytes = src_node->ReadAttr(name.data(), info.type, offset,
                                            buffer, chunk_size);
      if (bytes <= 0) {
        break;
      }

      dest_node->WriteAttr(name.data(), info.type, offset, buffer,
                           static_cast<size_t>(bytes));
      num_to_read -= bytes;
      offset += bytes;
    }
  }
}

status_t split_file(BEntry* src_entry, BDirectory* dest_dir,
                    BMessenger* progress, uint64 fragment_size,
                    uint16 fragment_count, const char* sep_string,
                    BString& first_chunk_name, const volatile bool* cancel) {
  const BAutolock auto_locker(&fs_utils_locker());
  if (!auto_locker.IsLocked()) {
    return B_ERROR;
  }

  std::array<char, B_FILE_NAME_LENGTH> dest_leaf{};
  src_entry->GetName(dest_leaf.data());
  if (!src_entry->IsFile()) {
    return bzr_error;
  }

  const int width = number_width(fragment_count);
  StatStruct src_stat;
  BFile src_file(src_entry, B_READ_ONLY);
  src_file.GetStat(&src_stat);

  std::vector<char> buffer(
      std::min(copy_buffer_size(src_stat.st_size), fragment_size));
  for (uint16 i = 0; i < fragment_count; i++) {
    BString dest_file_name;
    dest_file_name =
        std::format("{}{}{:0{}}", dest_leaf.data(), sep_string, i + 1, width)
            .c_str();
    BFile dest_file;
    if (dest_file.SetTo(dest_dir, dest_file_name.String(),
                        B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE) != B_OK) {
      return bzr_error;
    }

    const status_t result =
        copy_data(src_file, dest_file, buffer, fragment_size, progress, cancel,
                  dest_file_name.String());
    if (result == bzr_cancel) {
      dest_file.Unset();
      remove_entry(dest_dir, dest_file_name.String());
      return bzr_cancel;
    }
    if (result != B_OK) {
      return bzr_error;
    }

    // Copy attributes only for the first file
    if (i == 0) {
      dest_file.Unset();
      if (dest_file.SetTo(dest_dir, dest_file_name.String(), B_READ_WRITE) ==
          B_OK) {
        copy_attributes(&src_file, &dest_file, buffer.data(), buffer.size());
      }

      // Pass this information back to the caller!!
      first_chunk_name = dest_file_name;
    }

    copy_stat(dest_file, src_stat);
  }

  return bzr_done;
}

}  // namespace beezer_app
