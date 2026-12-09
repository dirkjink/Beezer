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

#include <libbeezer/archivers/tar_archiver.hpp>

#include <libbeezer/app_utils.hpp>
#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers/factories.hpp>
#include <libbeezer/shared.hpp>

#include <Debug.h>
#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <File.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include <stdio.h>   // NOLINT(modernize-deprecated-headers): POSIX's fdopen()
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <unistd.h>

namespace beezer::details {

#ifndef STATIC_LIB_BUILD
#endif

TarArchiver::TarArchiver() {
  // The list of supported mimetypes by this add-on, note the first (index 0)
  // mime-type in the list will be the one that will be used while creating
  // files using this add-on
  mime_list_.AddItem(strdup("application/tar"));
  mime_list_.AddItem(strdup("application/x-tar"));
  set_archive_type("tar");
  set_archive_extension(".tar");

  error_ = BZR_DONE;
  if (!is_binary_found(tar_path_.data(), BZR_TAR)) {
    error_ = BZR_BINARY_MISSING;
    return;
  }
}

TarArchiver::TarArchiver(bool /*isBeingDerived*/) {
  // This extra constructor is used by derived add-ons, here we
  // don't add file-types and extensions
  error_ = BZR_DONE;
  if (!is_binary_found(tar_path_.data(), BZR_TAR)) {
    error_ = BZR_BINARY_MISSING;
    return;
  }
}

bool TarArchiver::is_tar_file(const char* path) {
  BFile file(path, B_READ_ONLY);
  std::array<char, 5> magic{};
  return file.InitCheck() == B_OK &&
         file.ReadAt(257, magic.data(), sizeof(magic)) == sizeof(magic) &&
         memcmp(magic.data(), "ustar", sizeof(magic)) == 0;
}

status_t TarArchiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  std::array<char, len> line_string{};
  std::array<char, len> perm_str{};
  std::array<char, len> owner_str{};
  std::array<char, len> size_str{};
  std::array<char, len> day_str{};
  std::array<char, len> month_str{};
  std::array<char, len> year_str{};
  std::array<char, len> hour_str{};
  std::array<char, len> minute_str{};
  std::array<char, 80> date_str{};
  std::array<char, len> path_str{};
  // NewGUI port: every field as long as a line, so that no field of a line
  // overruns its buffer (Haiku's fixed sizes were overrun by a long name or
  // size), and empty when sscanf() does not reach it

  while (fgets(line_string.data(), len, fp) != nullptr) {
    strip_newline(line_string.data());

    clear_fields({perm_str.data(), owner_str.data(), size_str.data(),
                  day_str.data(), month_str.data(), year_str.data(),
                  hour_str.data(), minute_str.data(), path_str.data()});
    sscanf(line_string.data(),
           "%[^ ] %[^ ] %[0-9] %[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9]%[^\n]",
           perm_str.data(), owner_str.data(), size_str.data(), year_str.data(),
           month_str.data(), day_str.data(), hour_str.data(), minute_str.data(),
           path_str.data());

    struct tm time_struct{};
    time_t time_value = 0;
    make_time(&time_struct, &time_value, day_str.data(), month_str.data(),
              year_str.data(), hour_str.data(), minute_str.data(), "00");
    format_date(date_str.data(), 60, &time_struct);

    // Bugfix workaround for files/folders with space before them
    BString path_string = path_str.data();
    path_string.Remove(0, 1);

    // Handle linked files/folder by tar
    if (perm_str[0] == 'l') {
      BString full_path = path_string;
      // A link is "name -> target"; without the arrow the name stays whole
      // (Haiku's code took FindLast()'s -1 as an index of 65535)
      const int32 found_index = full_path.FindLast(" -> ");
      if (found_index >= 0) {
        full_path.Remove(found_index, full_path.Length() - found_index);
      }
      path_string = full_path.String();
    }

    // Check to see if last char of pathStr = '/' add it as folder, else as a
    // file
    const int32 path_length = path_string.Length() - 1;
    if ((path_length >= 0 && path_string[path_length] == '/') ||
        perm_str[0] == 'd') {
      entries_list_.AddItem(new ArchiveEntry(
          true, path_string.String(), size_str.data(), size_str.data(),
          date_str.data(), time_value, "-", "-"));
    } else {
      entries_list_.AddItem(new ArchiveEntry(
          false, path_string.String(), size_str.data(), size_str.data(),
          date_str.data(), time_value, "-", "-"));
    }
  }

  return BZR_DONE;
}

status_t TarArchiver::open(entry_ref* ref, BMessage* /*fileList*/) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  pipe_mgr_.flush_args();
  pipe_mgr_ << tar_path_.data() << "-tv" << "-f" << archive_path_.Path();

  // Currently, we don't list individual files specified in fileList. This is
  // because while deleting files from tar, it doesn't report the deleted files
  // thus the entire archive is reloaded after deleting, so specific files are
  // skipped

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle unloadable error here
  }

  status_t exit_code = 0;
  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  exit_code = read_open(out);

  fclose(out);

  err = fdopen(errdes[0], "r");
  exit_code = Archiver::read_err_stream(err, nullptr);
  fclose(err);

  return exit_code;
}

status_t TarArchiver::extract(entry_ref* ref_to_dir, BMessage* message,
                              BMessenger* progress, volatile bool* cancel) {
  // The folder is checked only for an extraction, which has a messenger
  int32 count = 0;
  const status_t check =
      check_extract(ref_to_dir, message, progress != nullptr, &count);
  if (check != BZR_DONE) {
    return check;
  }

  status_t exit_code = BZR_DONE;
  const BPath dir_path(ref_to_dir);

  // Setup argv, fill with selection names if needed
  pipe_mgr_.flush_args();
  pipe_mgr_ << tar_path_.data() << "-xpv" << "-f";
  pipe_mgr_ << archive_path_.Path() << "-C" << dir_path.Path();

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << supress_wildcards(path_string);
    }
  }

  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle unloadable error here
  }

  if (progress != nullptr) {
    resume_thread(tid);
  } else {
    wait_reading_away(tid, outdes.data());
  }

  close(errdes[1]);
  close(outdes[1]);

  if (progress != nullptr) {
    out = fdopen(outdes[0], "r");
    exit_code = read_extract(out, progress, cancel);
    fclose(out);
  } else {
    close(outdes[0]);
  }

  close(errdes[0]);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == BZR_CANCEL_ARCHIVER) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t TarArchiver::read_extract(FILE* fp, BMessenger* progress,
                                   const volatile bool* cancel) {
  // Reads output while extracting files and updates progress window (thru
  // messenger)
  std::array<char, 999> line_string{};

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return BZR_CANCEL_ARCHIVER;
    }

    strip_newline(line_string.data());
    const size_t len = strlen(line_string.data());
    if (len >= 1 && line_string[len - 1] != '/') {
      send_progress(progress, leaf_from_path(line_string.data()));
    }
  }

  return BZR_DONE;
}

status_t TarArchiver::test(char*& /*outputStr*/, BMessenger* /*progress*/,
                           volatile bool* /*cancel*/) {
  return BZR_NOT_SUPPORTED;
}

status_t TarArchiver::add(bool create_mode, const char* relative_path,
                          BMessage* message, BMessage* added_paths,
                          BMessenger* progress, volatile bool* cancel) {
  // Don't check if archive exists in createMode, otherwise check
  if (!create_mode) {
    const BEntry archive_entry(&archive_ref_, true);
    if (!archive_entry.Exists()) {
      return BZR_ARCHIVE_PATH_INIT_ERROR;
    }
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << tar_path_.data() << "-pv" << "-f" << archive_path_.Path()
            << "-r";

  int32 count = 0L;
  count = count_paths(message);
  if (count < 0) {
    return BZR_UNKNOWN;
  }

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << path_string;
    }
  }

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};

  if (relative_path != nullptr) {
    pipe_mgr_.set_working_directory(relative_path);
  }

  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle unloadable error here
  }

  resume_thread(tid);
  close(errdes[1]);
  close(outdes[1]);

  const BString output_str;
  out = fdopen(outdes[0], "r");
  status_t exit_code = read_add(out, added_paths, progress, cancel);
  if (exit_code != BZR_CANCEL_ARCHIVER) {
    err = fdopen(errdes[0], "r");
    exit_code = Archiver::read_err_stream(err);
    fclose(err);
  }
  fclose(out);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == BZR_CANCEL_ARCHIVER) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t TarArchiver::read_add(FILE* fp, BMessage* added_paths,
                               BMessenger* progress,
                               const volatile bool* cancel) {
  // Read output while adding files to archive
  status_t exit_code = BZR_DONE;
  std::array<char, 999> line_string{};

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      exit_code = BZR_CANCEL_ARCHIVER;
      break;
    }

    strip_newline(line_string.data());
    const char* file_name = final_path_component(line_string.data());

    // Don't update progress bar for folders
    if (file_name[0] != '\0' && file_name[strlen(file_name) - 1] != '/' &&
        (progress != nullptr)) {
      send_progress(progress, file_name);
    }

    (void)added_paths->AddString(path_field, line_string.data());
  }

  return exit_code;
}

status_t TarArchiver::delete_files(char*& output_str, BMessage* message,
                                   BMessenger* progress,
                                   volatile bool* cancel) {
  // Setup deleting process
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return BZR_ARCHIVE_PATH_INIT_ERROR;
  }

  int32 count = 0L;
  if (message != nullptr) {
    count = count_paths(message);
    if (count < 0) {
      return BZR_UNKNOWN;
    }
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << tar_path_.data() << "-pv" << "-f" << archive_path_.Path()
            << "--delete";

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << supress_wildcards(path_string);
    }
  }

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  status_t exit_code = read_delete(out, output_str, progress, cancel);
  if (exit_code != BZR_CANCEL_ARCHIVER) {
    err = fdopen(errdes[0], "r");
    exit_code = Archiver::read_err_stream(err);
    fclose(err);
  }
  fclose(out);

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == BZR_CANCEL_ARCHIVER) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t TarArchiver::read_delete(FILE* fp, char*& /*outputStr*/,
                                  BMessenger* /*progress*/,
                                  volatile bool* /*cancel*/) {
  std::array<char, 999> line_string{};
  while ((feof(fp) == 0) && (fgets(line_string.data(), 998, fp) != nullptr)) {
    ;
  }

  return BZR_DONE;
}

status_t TarArchiver::create(BPath* archive_path, const char* rel_path,
                             BMessage* file_list, BMessage* added_paths,
                             BMessenger* progress, volatile bool* cancel) {
  // true=>normalize path, which means everything otherthan the leaf must exist,
  // meaning we have everything ready and only need to create the leaf (by add)
  archive_path_.SetTo(archive_path->Path(), nullptr, true);

  const status_t result =
      add(true, rel_path, file_list, added_paths, progress, cancel);

  // Once creating is done, set m_archiveRef to pointed to the existing archive
  // file
  if (result == BZR_DONE) {
    const BEntry temp_entry(archive_path_.Path(), true);
    if (temp_entry.Exists()) {
      temp_entry.GetRef(&archive_ref_);
    }
  }

  return result;
}

BList TarArchiver::hidden_columns(BList* columns) const {
  // Indices are: 0-name 1-size 2-packed 3-ratio 4-path 5-date 6-method 7-crc
  // Tar.GZip or Tar don't have 2,3,6,7 -- Pure Gzip have all
  BList avail_list(*columns);
  avail_list.RemoveItems(0, 2);  // Remove 0 and 1

  // Now list has 0-packed 1-ratio 2-path 3-date 4-method 5-crc
  avail_list.RemoveItems(2, 2);  // Remove 2 and 3

  // Now list has 0-packed 1-ratio 2-method 3-crc <-- these columns are to be
  // hidden
  return avail_list;
}

bool TarArchiver::can_replace_files() const { return false; }

bool TarArchiver::can_partially_open() const { return false; }

// NewGUI port: in place of the add-on's load_archiver() (see archivers.cpp)
Archiver* new_tar_archiver() { return new TarArchiver(); }

}  // namespace beezer::details
