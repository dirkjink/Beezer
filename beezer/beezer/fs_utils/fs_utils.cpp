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
#include <File.h>
#include <FindDirectory.h>
#include <Node.h>
#include <Path.h>
#include <String.h>
#include <SymLink.h>
#include <fs_attr.h>
#include <libbeezer/newgui.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/Autolock.hpp>
#include <libngui/Locker.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include <sys/stat.h>
#include <unistd.h>

namespace beezer_app {

using StatStruct = struct stat;

// Global object declares
BLocker fs_utils_locker("_fs_utils_lock");

status_t copy_directory(BEntry* src_dir, BDirectory* dest_dir,
                        BMessenger* progress, volatile bool* cancel) {
  BAutolock auto_locker(&fs_utils_locker);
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
  // etc) This will copy all that to the destination directory as well
  BNode src_node(src_dir);
  BEntry dest_entry;
  dest_dir->GetEntry(&dest_entry);
  BNode dest_node(&dest_entry);
  const size_t buf_size = 1024UL * 128UL;
  char* buffer = new char[buf_size];
  copy_attributes(&src_node, &dest_node, buffer, buf_size);
  delete[] buffer;

  BDirectory dir(src_dir);
  BEntry entry;
  status_t exit_code = BZR_DONE;
  while (dir.GetNextEntry(&entry, false) == B_OK) {
    if (*cancel == true) {
      return BZR_CANCEL;
    }

    if (entry.IsDirectory() == false) {
      exit_code = copy_file(&entry, &sub_dir, progress, cancel);
    } else {
      exit_code = copy_directory(&entry, &sub_dir, progress, cancel);
    }
  }

  return exit_code;
}

void get_directory_info(BEntry* src_dir, int32& file_count, int32& folder_count,
                        off_t& total_size, volatile bool* cancel) {
  BAutolock auto_locker(&fs_utils_locker);
  if (!auto_locker.IsLocked()) {
    return;
  }

  if (cancel &&
      *cancel == true) {  // check for cancel again for finer granularity
    return;
  }

  // The fileCount, folderCount, totalSize must be initialized to zero before
  // this function is called (for the first time in its recursion - i.e. from
  // the calling program)
  folder_count++;
  BDirectory dir(src_dir);
  BEntry entry;
  while (dir.GetNextEntry(&entry, false) == B_OK) {
    if (cancel && *cancel == true) {
      return;
    }

    if (entry.IsDirectory() == false) {
      off_t size;
      entry.GetSize(&size);
      file_count++;
      total_size += size;
    } else {
      get_directory_info(&entry, file_count, folder_count, total_size, cancel);
    }
  }
}

void remove_directory(BDirectory* dir) {
  BAutolock auto_locker(&fs_utils_locker);
  if (!auto_locker.IsLocked()) {
    return;
  }

  // Remove all entries in the given directory, (including all subdirs), and the
  // dir itself
  BEntry entry;
  dir->Rewind();
  while (dir->GetNextEntry(&entry, false) == B_OK) {
    if (entry.IsDirectory() == true) {
      BDirectory sub_dir(&entry);
      remove_directory(&sub_dir);
    } else {
      entry.Remove();
    }
  }

  dir->GetEntry(&entry);
  if (entry.Exists()) {
    entry.Remove();
  }
}

BString create_temp_directory(const char* prefix, BDirectory** created_dir,
                              bool create_now) {
  BAutolock autolocker(&fs_utils_locker);
  if (!autolocker.IsLocked()) {
    return nullptr;
  }

  BString prefix_str = "bzr_";
  if (prefix) {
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
  bool made = mkdtemp(name) != nullptr;
  temp_dir_name.UnlockBuffer();
  if (made == false) {
    return {};
  }

  if (create_now) {
    if (created_dir) {
      *created_dir = new BDirectory(temp_dir_name.String());
    }
  } else {
    rmdir(temp_dir_name.String());
  }

  return temp_dir_name;
}

status_t copy_file(BEntry* src_entry, BDirectory* dest_dir,
                   BMessenger* progress, volatile bool* cancel) {
  BAutolock auto_locker(&fs_utils_locker);
  if (!auto_locker.IsLocked()) {
    return B_ERROR;
  }

  std::array<char, B_FILE_NAME_LENGTH> dest_leaf{};
  src_entry->GetName(dest_leaf.data());

  if (progress) {
    BMessage update_message(BZR_UPDATE_PROGRESS);
    BMessage reply('DUMB');
    (void)update_message.AddString("text", dest_leaf.data());
    (void)update_message.AddFloat("delta", 1.0f);
    (void)progress->SendMessage(update_message, &reply);
  }

  if (src_entry->IsSymLink())  // Handle copying of symlink
  {
    BSymLink src_link;
    BSymLink new_link;
    std::array<char, MAXPATHLEN> link_path{};

    src_link.SetTo(src_entry);
    src_link.ReadLink(link_path.data(), MAXPATHLEN - 1);

    if (dest_dir->CreateSymLink(dest_leaf.data(), link_path.data(),
                                &new_link) == B_OK) {
      return BZR_DONE;
    } else {
      return B_ERROR;
    }

  } else if (src_entry->IsFile())  // Handle copying of file
  {
    StatStruct src_stat;
    BFile src_file(src_entry, B_READ_ONLY);
    src_file.GetStat(&src_stat);

    const size_t min_buffer_size = 1024UL * 128UL;
    const size_t max_buffer_size = 1024UL * 1024UL;

    size_t buf_size = min_buffer_size;

    if (std::cmp_less(buf_size, src_stat.st_size)) {
      // File is bigger than buffer size; find an optimal buffer size for
      // copying
      system_info sys_info;
      get_system_info(&sys_info);

      auto free_size = static_cast<size_t>(
          (sys_info.max_pages - sys_info.used_pages) * B_PAGE_SIZE);
      buf_size = free_size / 4;                // take 1/4 of RAM max
      buf_size -= buf_size % (16UL * 1024UL);  // Round to 16 KB boundaries
      if (buf_size < min_buffer_size) {        // at least kMinBufferSize
        buf_size = min_buffer_size;
      } else if (buf_size > max_buffer_size) {  // no more than kMaxBufferSize
        buf_size = max_buffer_size;
      }
    }

    BFile dest_file;
    status_t err = dest_file.SetTo(dest_dir, dest_leaf.data(),
                                   B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);
    if (err != B_OK) {
      return err;
    }

    char* buffer = new char[buf_size];
    for (;;) {
      if (cancel && *cancel == true) {
        dest_file.Unset();

        BEntry dest_entry;
        if (dest_dir->FindEntry(dest_leaf.data(), &dest_entry) == B_OK) {
          dest_entry.Remove();
        }

        return BZR_CANCEL;
      }

      ssize_t bytes = src_file.Read(buffer, buf_size);
      if (bytes > 0) {
        ssize_t result = dest_file.Write(buffer, (size_t)bytes);
        if (result != bytes) {
          delete[] buffer;  // NewGUI port: Haiku's version leaked it here
          return B_ERROR;
        }
      } else {
        break;
      }
    }

    copy_attributes(&src_file, &dest_file, buffer, buf_size);
    delete[] buffer;

    dest_file.SetPermissions(src_stat.st_mode);
    dest_file.SetOwner(src_stat.st_uid);
    dest_file.SetGroup(src_stat.st_gid);
    dest_file.SetModificationTime(src_stat.st_mtime);
    // NewGUI port: Linux has no creation time in struct stat (Haiku: st_crtime)
  }
  return BZR_DONE;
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

    ssize_t bytes;
    auto num_to_read = (ssize_t)info.size;

    for (off_t offset = 0; num_to_read > 0; offset += bytes) {
      auto chunk_size = (size_t)num_to_read;
      if (chunk_size > buf_size) {
        chunk_size = buf_size;
      }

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

status_t split_file(BEntry* src_entry, BDirectory* dest_dir,
                    BMessenger* progress, uint64 fragment_size,
                    uint16 fragment_count, char* sep_string,
                    BString& first_chunk_name, volatile bool* cancel) {
  BAutolock auto_locker(&fs_utils_locker);
  if (!auto_locker.IsLocked()) {
    return B_ERROR;
  }

  off_t size;
  std::array<char, B_FILE_NAME_LENGTH> dest_leaf{};
  src_entry->GetName(dest_leaf.data());
  src_entry->GetSize(&size);

  BString output_name = dest_leaf.data();

  if (src_entry->IsFile() == false) {  // Handle reading of file
    return BZR_ERROR;
  }

  // Now determine the width of numbers needed for proper alphabetical sort
  int8 width = 0;
  int64 numerator = fragment_count;
  while (numerator > 0) {
    numerator /= 10;
    width++;
  }

  if (width == 1) {  // Minimum is 01, 02, 03... not 1, 2, 3 even when pieces
                     // are less than 10
    width++;
  }

  StatStruct src_stat;
  BFile src_file(src_entry, B_READ_ONLY);
  src_file.GetStat(&src_stat);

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
    if (buf_size < min_buffer_size) {        // at least kMinBufferSize
      buf_size = min_buffer_size;
    } else if (buf_size > max_buffer_size) {  // no more than kMaxBufferSize
      buf_size = max_buffer_size;
    }
  }

  if (buf_size > fragment_size) {
    buf_size = fragment_size;
  }

  size_t buf_size_original = buf_size;
  for (uint16 i = 0; i < fragment_count; i++) {
    BFile dest_file;
    BString dest_file_name;
    dest_file_name.SetToFormat("%s%s%0*d", dest_leaf.data(), sep_string,
                               (int)width, i + 1);

    status_t err = dest_file.SetTo(dest_dir, dest_file_name.String(),
                                   B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);

    if (err != B_OK) {
      return BZR_ERROR;
    }

    // Restore bufferSize to original buffer size!
    if (buf_size != buf_size_original) {
      buf_size = buf_size_original;
    }

    char* buffer = new char[buf_size];
    uint64 bytes_written = 0;
    for (;;) {
      if (cancel && *cancel == true) {
        dest_file.Unset();

        BEntry dest_entry;
        if (dest_dir->FindEntry(dest_file_name.String(), &dest_entry) == B_OK) {
          dest_entry.Remove();
        }

        return BZR_CANCEL;
      }

      // Example: Fragment size = 1.4 MB
      //         bufSize = 1 MB
      //         so it will write 1 MB, then another 1 MB, but no we must write
      //         only 0.4 MB
      //         -- the below check does that, i.e. sets buffersize as 0.4 MB
      // Thus change buffersize to write denominations less than buffersize :)

      if (fragment_size - bytes_written < buf_size) {
        buf_size = fragment_size - bytes_written;
      }

      ssize_t bytes = src_file.Read(buffer, buf_size);
      if (bytes > 0) {
        ssize_t result = dest_file.Write(buffer, (size_t)bytes);

        if (progress) {
          BMessage update_message(BZR_UPDATE_PROGRESS);
          BMessage reply('DUMB');
          (void)update_message.AddString("text", dest_file_name.String());
          (void)update_message.AddFloat("delta", (float)result);
          (void)progress->SendMessage(update_message, &reply);
        }

        if (result != bytes) {
          return BZR_ERROR;
        } else {
          bytes_written += static_cast<uint64>(bytes);
        }
      } else {
        break;
      }

      if (bytes_written >= fragment_size) {
        break;
      }
    }

    // Copy attributes only for the first file
    if (i == 0) {
      BString buf_file_name;
      buf_file_name.SetToFormat("%s%s%0*d", dest_leaf.data(), sep_string,
                                (int)width, 1);
      dest_file.Unset();
      status_t err =
          dest_file.SetTo(dest_dir, buf_file_name.String(), B_READ_WRITE);

      if (err == B_OK) {
        copy_attributes(&src_file, &dest_file, buffer, buf_size);
      }

      // Pass this information back to the caller!!
      first_chunk_name = buf_file_name;
    }

    delete[] buffer;
    dest_file.SetPermissions(src_stat.st_mode);
    dest_file.SetOwner(src_stat.st_uid);
    dest_file.SetGroup(src_stat.st_gid);
    dest_file.SetModificationTime(src_stat.st_mtime);
    // NewGUI port: Linux has no creation time in struct stat (Haiku: st_crtime)
  }

  return BZR_DONE;
}

}  // namespace beezer_app
