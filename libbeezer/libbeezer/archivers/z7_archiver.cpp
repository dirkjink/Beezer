/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * Copyright (c) 2011, Marcin Konicki (aka ahwayakchih)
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

#include <libbeezer/archivers/z7_archiver.hpp>

#include <libbeezer/app_utils.hpp>
#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers/factories.hpp>
#include <libbeezer/archivers/scan_fields.hpp>
#include <libbeezer/archivers/z7_strings.hpp>
#include <libbeezer/shared.hpp>

#include <Debug.h>
#include <Entry.h>
#include <Errors.h>
#include <Node.h>
#include <NodeInfo.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include <stdio.h>   // NOLINT(modernize-deprecated-headers): POSIX's fdopen()
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <time.h>    // NOLINT(modernize-deprecated-headers): POSIX's timegm()
#include <unistd.h>

namespace beezer::details {

namespace {

// The program of the format, searched in PATH
constexpr const char* z7_program = "7za";

}  // namespace

Z7Archiver::Z7Archiver() {
  // The list of supported mimetypes by this add-on, note the first (index 0)
  // mime-type in the list will be the one that will be used while creating
  // files using this add-on
  mime_list_.AddItem(strdup("application/x-7z-compressed"));
  mime_list_.AddItem(strdup("application/x-7zip-compressed"));
  mime_list_.AddItem(strdup("application/x-7zip"));
  mime_list_.AddItem(strdup("application/7zip"));
  set_archive_type("7zip");
  set_archive_extension(".7z");

  error_ = bzr_done;
  // Detect 7z binary
  if (!is_binary_found(z7_path_.data(), z7_program)) {
    error_ = bzr_binary_missing;
    return;
  }
}

status_t Z7Archiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  std::array<char, len> line_string{};
  std::array<char, len> attr_str{};
  std::array<char, len> size_str{};
  std::array<char, len> packed_str{};
  std::array<char, len> day_str{};
  std::array<char, len> month_str{};
  std::array<char, len> year_str{};
  std::array<char, len> hour_str{};
  std::array<char, len> minute_str{};
  std::array<char, len> second_str{};
  std::array<char, 90> date_str{};
  std::array<char, len> path_str{};
  // NewGUI port: every field as long as a line, so that no field of a line
  // overruns its buffer (Haiku's fixed sizes were overrun by a long name or
  // size), and empty when scan_fields() does not reach it. The rows are those
  // between the two lines of dashes; Haiku's version skipped 17 lines of
  // p7zip's header, which 7-Zip 23 (Linux distributions since 2024) prints with
  // other lines
  bool in_table = false;

  while (fgets(line_string.data(), len, fp) != nullptr) {
    if (strncmp(line_string.data(), "-------------------", 19) == 0) {
      if (in_table) {
        break;
      }
      in_table = true;
      continue;
    }
    if (!in_table) {
      continue;
    }

    strip_newline(line_string.data());
    packed_str[0] = 0;

    clear_fields({attr_str.data(), size_str.data(), packed_str.data(),
                  day_str.data(), month_str.data(), year_str.data(),
                  hour_str.data(), minute_str.data(), second_str.data(),
                  path_str.data()});
    scan_fields(line_string.data(),
                "%[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9]:%[0-9] %[^ ] %[0-9] %[0-9]",
                {year_str, month_str, day_str, hour_str, minute_str, second_str,
                 attr_str, size_str, packed_str});

    // packed size is not there if file is in solid block with others, only
    // first from block has packed size which shows size for whole block.
    if (strcmp(packed_str.data(), "") == 0) {
      strcpy(packed_str.data(), "0");
    }

    // file name always starts from 53rd char (NewGUI port: only if the line
    // reaches it, cut to the buffer and always terminated; Haiku's version read
    // past a shorter line, and strncpy() left a name of the buffer's length
    // unterminated)
    const size_t line_length = strlen(line_string.data());
    const char* name = line_length > 53 ? line_string.data() + 53 : "";
    const size_t name_length =
        std::min(strlen(name), sizeof(path_str) - 2);  // room for "/" and NUL
    memcpy(path_str.data(), name, name_length);
    path_str[name_length] = '\0';
    if (path_str[0] == '\0') {
      continue;
    }

    struct tm time_struct{};
    time_t time_value = 0;
    make_time(&time_struct, &time_value, day_str.data(), month_str.data(),
              year_str.data(), hour_str.data(), minute_str.data(),
              second_str.data());
    // NewGUI port: the listing is in UTC (open() runs 7za with TZ=UTC); the
    // date shows in local time
    time_value = timegm(&time_struct);
    localtime_r(&time_value, &time_struct);
    format_date(date_str.data(), 60, &time_struct);

    // Check if it's directory
    if (strstr(attr_str.data(), "D") != nullptr) {
      // Beezer's window will not show empty directory if it doesn't have "/" at
      // the and of name :(
      strcpy(path_str.data() + strlen(path_str.data()), "/");

      entries_list_.AddItem(new ArchiveEntry(
          true, path_str.data(), size_str.data(), packed_str.data(),
          date_str.data(), time_value, "", ""));
    } else {
      entries_list_.AddItem(new ArchiveEntry(
          false, path_str.data(), size_str.data(), packed_str.data(),
          date_str.data(), time_value, "", ""));
    }
  }

  return bzr_done;
}

status_t Z7Archiver::open(entry_ref* ref, Message* /*fileList*/) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  pipe_mgr_.flush_args();
  pipe_mgr_ << z7_path_.data() << "l" << archive_path_.Path();
  // NewGUI port: 7-Zip 23 converts the times to local time with the offset of
  // today, not of the file's date (a date in summer shows an hour early in
  // winter); in UTC there is nothing to convert, and read_open() reads the
  // times as UTC
  pipe_mgr_.set_environment("TZ", "UTC");

  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle 7zip unloadable error here
  }

  status_t exit_code = 0;
  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  exit_code = read_open(out);
  fclose(out);

  close(errdes[0]);

  return exit_code;
}

status_t Z7Archiver::extract(entry_ref* ref_to_dir, Message* message,
                             Messenger* progress, volatile bool* cancel) {
  // The folder is checked only for an extraction, which has a messenger
  int32 count = 0;
  const status_t check =
      check_extract(ref_to_dir, message, progress != nullptr, &count);
  if (check != bzr_done) {
    return check;
  }

  status_t exit_code = bzr_done;
  const BPath dir_path(ref_to_dir);

  // Setup argv, fill with selection names if needed
  pipe_mgr_.flush_args();
  BString combo("-o");
  combo << dir_path.Path();
  pipe_mgr_ << z7_path_.data() << "x" << "-bb1" << combo.String();

  if (progress !=
      nullptr)  // Only enable extract options when user is NOT viewing
  {
    if (is_marked(no_overwrite_label)) {
      pipe_mgr_ << "-aos";
    } else if (is_marked(rename_existing_label)) {
      pipe_mgr_ << "-aot";
    } else if (is_marked(rename_extracted_label)) {
      pipe_mgr_ << "-aou";
    } else {
      pipe_mgr_ << "-aoa";
    }
  } else {
    pipe_mgr_ << "-aoa";
  }

  combo = password();
  if (combo != "") {
    combo.Prepend("-p");
  } else {
    combo.Prepend("-p-");
  }
  pipe_mgr_ << combo.String();
  pipe_mgr_ << archive_path_.Path();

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
    return B_ERROR;  // Handle 7zip unloadable error here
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
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t Z7Archiver::read_extract(FILE* fp, Messenger* progress,
                                  const volatile bool* cancel) {
  status_t exit_code = bzr_done;

  // Reads output of 7zip while extracting files and updates progress window
  // (thru messenger)
  std::array<char, 928> line_string{};
  BString buf;

  while (fgets(line_string.data(), 927, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    strip_newline(line_string.data());
    buf = line_string.data();
    int32 found = buf.FindFirst("Extracting");

    // NewGUI port: 7-Zip 23 names the file after "- ", and starts with
    // "Extracting archive: <path>"
    if (strncmp(line_string.data(), "Extracting archive:", 19) == 0) {
      continue;
    }
    if (found == 0 || strncmp(line_string.data(), "- ", 2) == 0) {
      BString error;
      if (found == 0) {
        buf.ReplaceFirst("Extracting  ", "");
      } else {
        buf.Remove(0, 2);
      }
      found = buf.FindLast("     ");
      if (found > 0) {
        error = buf.String() + found + 5;
        buf.Truncate(found);
        exit_code = bzr_errstream_found;
      }

      send_progress(progress, leaf_from_path(buf.String()),
                    error.Length() > 0 ? error.String() : nullptr);
    } else if (buf.FindFirst("No files to process") == 0) {
      send_progress(progress, nullptr, "Files not found");
      exit_code = bzr_error;
    }
  }

  return exit_code;
}

status_t Z7Archiver::test(char*& output_str, Messenger* progress,
                          volatile bool* cancel) {
  // Setup the archive testing process
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return bzr_archive_path_init_error;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << z7_path_.data() << "t" << "-bb1";

  // 0.07: Added password input while testing, also
  //        Added "-bd" flag to disable percentage display in output
  BString combo = password();
  if (combo != "") {
    combo.Prepend("-p");
  } else {
    combo.Prepend("-p-");
  }

  pipe_mgr_ << "-bd" << combo.String() << archive_path_.Path();

  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle 7zip unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(outdes[1]);
  close(errdes[1]);

  // 7za outputs everything to stderr, so 7zip worker redirects everything to
  // stdout
  out = fdopen(outdes[0], "r");
  const status_t exit_code = read_test(out, output_str, progress, cancel);
  fclose(out);

  close(errdes[0]);

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  return exit_code;
}

status_t Z7Archiver::read_test(FILE* fp, char*& output_str, Messenger* progress,
                               const volatile bool* cancel) {
  // Simply read the entire output of the test process and dump it to the error
  // window (though it need not be an error, it will simply report the output of
  // 7za t
  status_t exit_code = bzr_done;
  BString full_output_str;

  bool started_actual_test = false;
  bool err_flag = false;
  std::array<char, 999> line_string{};

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    strip_newline(line_string.data());
    full_output_str << line_string.data() << "\n";

    // Skip blank lines
    if (strlen(line_string.data()) > 1) {
      char* testing_str = line_string.data();
      testing_str += count_chars_in_front(testing_str, ' ');

      // NewGUI port: 7-Zip 23. "Testing archive:" comes before "Testing",
      // which names a file, and has the same body as a later branch.
      // NOLINTNEXTLINE(bugprone-branch-clone)
      if (strncmp(testing_str, "Testing archive:", 16) == 0) {
        started_actual_test = true;
      } else if (strncmp(testing_str, "Testing", 7) == 0 ||
                 strncmp(testing_str, "T ", 2) == 0) {
        BString path_str = testing_str;
        path_str.Remove(
            0, testing_str[1] == ' ' ? 2 : 12);  // Removes "T " or "Testing "

        // Trim right side spaces as this is only a test operation
        trim_trailing_spaces(path_str);

        send_progress(progress, final_path_component(path_str.String()));
      } else if (strncmp(testing_str, "Processing archive:", 19) ==
                 0) {  // test process started
        started_actual_test = true;
      } else if (strncmp(testing_str, "Everything is Ok", 16) == 0 &&
                 !err_flag) {
        // Important we check this before error, error should be the last to be
        // checked
        exit_code = bzr_done;
        // Set startedActualTest to false after we've found this string
        // Newer versions of 7za have output after this
        started_actual_test = false;
      } else if (started_actual_test) {
        // Check for empty archive warning, in which case it isn't an error, so
        // skip setting errFlag (NewGUI port: nor the archive's properties 7-Zip
        // 23 lists, "--" and "Name = value")
        if (strncmp(testing_str, "No files to process", 19) != 0 &&
            strcmp(testing_str, "--") != 0 &&
            strstr(testing_str, " = ") == nullptr) {
          // most possibly an error as test has started and it isn't one of the
          // above lines
          err_flag = true;
          exit_code = bzr_errstream_found;
        }
      }
    }
  }

  output_str = new char[static_cast<size_t>(full_output_str.Length()) + 1];
  strcpy(output_str, full_output_str.String());

  return exit_code;
}

bool Z7Archiver::supports_folder_entity() const {
  // p7zip will delete whole folder with it's content given folder name
  return true;
}

bool Z7Archiver::can_replace_files() const {
  // TODO: if p7zip can't replace files in solid blocks, maybe we should return
  // false here if we notice
  //    that archive contains any blocks?
  // In any case, if we return false, Beezer will reload the entire archive for
  // every addition
  return true;
}

bool Z7Archiver::can_partially_open() const {
  // TODO: when p7zip gets fixed output for progress info, and we can be sure
  // about file names (right now it
  //    adds space chars after file name, which makes handling file names with
  //    space chars at the end impossible), make this return true, so there will
  //    be no need to list archive each time
  return false;
}

bool Z7Archiver::supports_password() const { return true; }

status_t Z7Archiver::add(bool create_mode, const char* relative_path,
                         Message* message, Message* added_paths,
                         Messenger* progress, volatile bool* cancel) {
  // Don't check if archive exists in createMode, otherwise check
  if (!create_mode) {
    const BEntry archive_entry(&archive_ref_, true);
    if (!archive_entry.Exists()) {
      return bzr_archive_path_init_error;
    }
  }

  pipe_mgr_.flush_args();

  widgets::Menu* ratio_menu = settings_menu_->find_item(level0_label)->menu();
  const std::string level =
      std::format("-mx{:.1}", ratio_menu->find_marked()->label());
  pipe_mgr_ << z7_path_.data() << "a" << "-bb1" << level.c_str();

  if (is_marked(multi_threaded_label)) {
    pipe_mgr_ << "-mmt";
  }

  BString combo = password();
  if (combo != "") {
    combo.Prepend("-p");
    pipe_mgr_ << combo.String();
  }

  // 7za can't delete/update files inside solid blocks :(
  // Delete/update works only on whole solid block (so all files in such block
  // have to be targeted). Also files inside solid blocks do not show compressed
  // size. Of course using -msoff will not help with handling solid blocks in
  // archives made by other apps.
  if (!is_marked(use_solid_blocks_label)) {
    pipe_mgr_ << "-ms=off";
  }

  // 0.07: Added "-bd" switch to prevent percentage display in output
  pipe_mgr_ << "-bd" << archive_path_.Path();

  int32 count = 0L;
  count = count_paths(message);
  if (count < 0) {
    return bzr_unknown;
  }

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << path_string;
    }
  }

  // 7z[a] outputs everything to stderr! so 7zip worker redirects everything to
  // stdout
  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};

  if (relative_path != nullptr) {
    pipe_mgr_.set_working_directory(relative_path);
  }

  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle 7zip unloadable error here
  }

  resume_thread(tid);
  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  const status_t exit_code = read_add(out, added_paths, progress, cancel);
  fclose(out);

  close(errdes[0]);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  set_mime_type();
  return exit_code;
}

status_t Z7Archiver::read_add(FILE* fp, Message* added_paths,
                              Messenger* progress,
                              const volatile bool* cancel) {
  // Read output while adding files to archive
  status_t exit_code = bzr_done;
  Message update_message(bzr_update_progress);
  const Message reply('DUMB');
  (void)update_message.add_float("delta", 1.0);

  std::array<char, 999> line_string{};
  bool no_error = false;

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    strip_newline(line_string.data());
    const bool new_format =
        strncmp(line_string.data(), "+ ", 2) == 0;  // NewGUI port: 7-Zip 23
    if (new_format || strncmp(line_string.data(), "Compressing  ", 13) == 0) {
      const BString file_path =
          text_after(line_string.data(), new_format ? 2 : 13);
      const char* file_name = final_path_component(file_path.String());

      // Don't update progress bar for folders
      if (file_name[0] != '\0' && file_name[strlen(file_name) - 1] != '/' &&
          (progress != nullptr)) {
        send_progress(progress, file_name);
      }

      (void)added_paths->add_string(path_field, file_path.String());
    } else if (strncmp(line_string.data(), "Everything is Ok", 16) == 0) {
      no_error = true;
    }
  }

  if (!no_error) {
    exit_code = bzr_errstream_found;
  }

  return exit_code;

  //    int readingPercent = 0;
  //    while (1)
  //    {
  //        BString buf;
  //        int c;
  //        while (1)
  //        {
  //           c = fgetc (fp);
  //           if (c == EOF || c == '\r' || c == '\n')
  //           {
  //               readingPercent = 0;
  //               break;
  //           }
  //           else if (c == '')
  //           {
  //               readingPercent++;
  //               if (readingPercent == 1 && currentFileName.Length() < 1)
  //                  break;
  //           }
  //           else if (c == '%' && readingPercent > 0)
  //           {
  //               readingPercent = 0;
  //               break;
  //           }
  //           else
  //               buf << (char)c;
  //        }
  //
  //        if (c == EOF)
  //           break;
  //
  //        if (cancel && *cancel == true)
  //        {
  //           exitCode = bzr_cancel_archiver;
  //           break;
  //        }
  //
  //        if (c == '\r')
  //           continue;
  //        else if (c == '' && readingPercent == 1 && currentFileName.Length()
  //        < 1)
  //        {
  //           int32 found = buf.FindFirst ("Compressing");
  //           if (found == 0)
  //           {
  //               buf.ReplaceFirst ("Compressing  ", "");
  //               // TODO: again problem with spaces... p7zip puts space chars
  //               between file name and  staring percents
  //               //        since it's just for reading progress output we can
  //               leave those spaces for now.
  //               //        When p7zip will fix that, we can add better
  //               checking here ;) currentFileName = buf;
  //
  //               // TODO: uncomment this when Beezer will let for partial
  //               updates (ie. 25%, 33%...).
  //               //updateMessage.RemoveName ("text");
  //               //updateMessage.AddString ("text", LeafFromPath
  //               (buf.String()));
  //               //updateMessage.ReplaceFloat("delta", 0.1);
  //               //progress->SendMessage (&updateMessage, &reply);
  //           }
  //        }
  //        else if (c == '%')
  //        {
  //           int percent = atoi(buf.String());
  //           if (percent > 0)
  //           {
  //               // TODO: uncomment this when Beezer will let for partial
  //               updates (ie. 25%, 33%...).
  //               //updateMessage.ReplaceFloat("delta", percent / 100);
  //               //progress->SendMessage (&updateMessage, &reply);
  //           }
  //        }
  //        else if (c == '\n' && currentFileName.Length() > 0)
  //        {
  //           // TODO: comment out this when Beezer will let for partial
  //           updates (ie. 25%, 33%...)? updateMessage.RemoveName ("text");
  //           updateMessage.AddString ("text", LeafFromPath
  //           (currentFileName.String()));
  //
  //           // TODO: uncomment this when Beezer will let for partial updates
  //           (ie. 25%, 33%...).
  //           //updateMessage.ReplaceFloat("delta", 1.0);
  //           progress->SendMessage (&updateMessage, &reply);
  //           addedPaths->AddString (kPath, currentFileName.String());
  //           currentFileName = "";
  //        }
  //        else
  //        {
  //           int32 found = buf.FindFirst("Error:");
  //           if (found == 0) {
  //               exitCode = bzr_errstream_found;
  //           }
  //        }
  //    }

  return exit_code;
}

status_t Z7Archiver::delete_files(char*& output_str, Message* message,
                                  Messenger* progress, volatile bool* cancel) {
  // WARNING! 7z currently can't delete/update specific files in solid block,
  // and will return
  //    error when trying to delete such file

  // Setup deleting process
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return bzr_archive_path_init_error;
  }

  int32 count = 0L;
  if (message != nullptr) {
    count = count_paths(message);
    if (count < 0) {
      return bzr_unknown;
    }
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << z7_path_.data() << "d" << "-bb1" << archive_path_.Path();

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << supress_wildcard_set(path_string);
    }
  }

  // 7z outputs everything to stderr!
  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle 7zip unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  const status_t exit_code = read_delete(out, output_str, progress, cancel);
  fclose(out);

  close(errdes[0]);

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  set_mime_type();
  return exit_code;
}

status_t Z7Archiver::read_delete(FILE* fp, char*& output_str,
                                 Messenger* /*progress*/,
                                 const volatile bool* cancel) {
  status_t exit_code = B_ERROR;
  BString full_output_str;

  const int32 len = B_PATH_NAME_LENGTH + sizeof("Delete ") - 1 + 2;
  std::array<char, len> line_string{};

  while (fgets(line_string.data(), len - 1, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    strip_newline(line_string.data());
    full_output_str << line_string.data() << "\n";

    if (strstr(line_string.data(), "Everything is Ok") == line_string.data()) {
      exit_code = bzr_done;
    }

    if (strstr(line_string.data(), "Error:") == line_string.data()) {
      exit_code = bzr_errstream_found;
    }
  }

  output_str = new char[static_cast<size_t>(full_output_str.Length()) + 1];
  strcpy(output_str, full_output_str.String());
  return exit_code;
}

status_t Z7Archiver::create(BPath* archive_path, const char* rel_path,
                            Message* file_list, Message* added_paths,
                            Messenger* progress, volatile bool* cancel) {
  // true=>normalize path, which means everything otherthan the leaf must exist,
  // meaning we have everything ready and only need to create the leaf (by add)
  archive_path_.SetTo(archive_path->Path(), nullptr, true);

  const status_t result =
      add(true, rel_path, file_list, added_paths, progress, cancel);

  // Once creating is done, set m_archiveRef to pointed to the existing archive
  // file
  if (result == bzr_done) {
    const BEntry temp_entry(archive_path_.Path(), true);
    if (temp_entry.Exists()) {
      temp_entry.GetRef(&archive_ref_);
    }

    set_mime_type();
  }

  return result;
}

void Z7Archiver::build_default_menu() {
  std::unique_ptr<widgets::MenuItem> item;

  set_settings_menu(std::make_unique<widgets::Menu>(type_str_));

  // Build the header-level sub-menu
  auto ratio_menu = std::make_unique<widgets::Menu>(compression_level_label);
  ratio_menu->set_radio_mode(true);

  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level0_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level1_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level5_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level7_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level9_label, nullptr));

  ratio_menu->find_item(level5_label)->set_marked(true);

  // Build the "While adding" sub-menu
  auto add_menu = std::make_unique<widgets::Menu>(adding_label);
  add_menu->set_radio_mode(false);

  item = std::make_unique<widgets::MenuItem>(
      use_solid_blocks_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(false);
  add_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      multi_threaded_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(true);
  add_menu->add_item(std::move(item));

  // Build the "While extracting" sub-menu
  auto extract_menu = std::make_unique<widgets::Menu>(extracting_label);
  extract_menu->set_radio_mode(true);

  extract_menu->add_item(
      std::make_unique<widgets::MenuItem>(overwrite_label, nullptr));
  extract_menu->add_item(
      std::make_unique<widgets::MenuItem>(no_overwrite_label, nullptr));
  extract_menu->add_item(
      std::make_unique<widgets::MenuItem>(rename_existing_label, nullptr));
  extract_menu->add_item(
      std::make_unique<widgets::MenuItem>(rename_extracted_label, nullptr));

  extract_menu->find_item(overwrite_label)->set_marked(true);

  // Add sub-menus to settings menu
  settings_menu_->add_item(std::move(ratio_menu));
  settings_menu_->add_item(std::move(add_menu));
  settings_menu_->add_item(std::move(extract_menu));
}

void Z7Archiver::set_mime_type() {
  // It seems the 7zip binary resets the mime-type of archives to
  // "application/octet-stream", after operations such as delete, add, create -
  // this function sets it back to the correct type
  BNode node(archive_path_.Path());
  if (node.InitCheck() == B_OK) {
    BNodeInfo node_info(&node);
    node_info.SetType(static_cast<const char*>(mime_list_.ItemAtFast(0L)));
  }
}

// NewGUI port: in place of the add-on's load_archiver() (see archivers.cpp)
Archiver* new_z7_archiver() { return new Z7Archiver(); }

}  // namespace beezer::details
