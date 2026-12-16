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

#include <libbeezer/archivers/zip_archiver.hpp>

#include <libbeezer/app_utils.hpp>
#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers/factories.hpp>
#include <libbeezer/archivers/scan_fields.hpp>
#include <libbeezer/archivers/zip_strings.hpp>
#include <libbeezer/shared.hpp>

#include <Debug.h>
#include <Entry.h>
#include <Errors.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <format>
#include <fstream>
#include <ios>
#include <memory>
#include <string>
#include <utility>

#include <stdio.h>   // NOLINT(modernize-deprecated-headers): POSIX's fdopen()
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <unistd.h>

namespace beezer::details {

namespace {

// The programs of the format, searched in PATH
constexpr const char* zip_program = "zip";
constexpr const char* unzip_program = "unzip";
constexpr const char* zipnote_program = "zipnote";

}  // namespace

ZipArchiver::ZipArchiver() {
  // The list of supported mimetypes by this add-on, note the first (index 0)
  // mime-type in the list will be the one that will be used while creating
  // files using this add-on
  mime_list_.AddItem(strdup("application/zip"));
  mime_list_.AddItem(strdup("application/x-zip"));
  mime_list_.AddItem(strdup("application/x-zip-compressed"));
  set_archive_type("zip");
  set_archive_extension(".zip");

  error_ = bzr_done;
  // Detect zip, unzip binary
  if (!is_binary_found(unzip_path_.data(), unzip_program) ||
      !is_binary_found(zip_path_.data(), zip_program)) {
    error_ = bzr_binary_missing;
    return;
  }

  // Detect zipnote binary (optional)
  if (!is_binary_found(zipnote_path_.data(), zipnote_program)) {
    error_ = bzr_optional_binary_missing;
    zipnote_path_[0] = '\0';
  }
}

status_t ZipArchiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  std::array<char, len> line_string{};
  std::array<char, len> size_str{};
  std::array<char, len> method_str{};
  std::array<char, len> packed_str{};
  std::array<char, len> ratio_str{};
  std::array<char, len> day_str{};
  std::array<char, len> month_str{};
  std::array<char, len> year_str{};
  std::array<char, len> hour_str{};
  std::array<char, len> minute_str{};
  std::array<char, 90> date_str{};
  std::array<char, len> crc_str{};
  std::array<char, len> path_str{};
  // NewGUI port: every field as long as a line, so that no field of a line
  // overruns its buffer (Haiku's fixed sizes were overrun by a long name or
  // size), and empty when scan_fields() does not reach it

  // NewGUI port: the loops end when fgets() reads nothing (Haiku's version went
  // on with the last line, or with an uninitialized one for an empty listing,
  // until feof())
  bool more = fgets(line_string.data(), len, fp) != nullptr;
  while (more && (strstr(line_string.data(), "--------") == nullptr)) {
    more = fgets(line_string.data(), len, fp) != nullptr;
  }

  more = more && fgets(line_string.data(), len, fp) != nullptr;

  while (more && (strstr(line_string.data(), "--------") == nullptr)) {
    strip_newline(line_string.data());

    clear_fields({size_str.data(), method_str.data(), packed_str.data(),
                  ratio_str.data(), day_str.data(), month_str.data(),
                  year_str.data(), hour_str.data(), minute_str.data(),
                  crc_str.data(), path_str.data()});
    scan_fields(
        line_string.data(),
        " %[0-9]  %[^ ] %[0-9]  %[^ ]  %[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9]  "
        "%[^ ]%[^\n]",
        {size_str, method_str, packed_str, ratio_str, month_str, day_str,
         year_str, hour_str, minute_str, crc_str, path_str});

    // Workaround bug fix, for paths with space before
    BString path_string = path_str.data();
    path_string.Remove(0, 2);

    // NewGUI port: Info-ZIP's unzip on Linux lists the date as year-month-day,
    // Haiku's as month-day-year; the order of the three numbers is told by the
    // year's four digits
    if (strlen(month_str.data()) == 4) {
      std::array<char, sizeof(month_str)> first{};
      strcpy(first.data(), month_str.data());
      strcpy(month_str.data(), day_str.data());
      strcpy(day_str.data(), year_str.data());
      strcpy(year_str.data(), first.data());
    }

    struct tm time_struct{};
    time_t time_value = 0;
    make_time(&time_struct, &time_value, day_str.data(), month_str.data(),
              year_str.data(), hour_str.data(), minute_str.data(), "00");
    format_date(date_str.data(), 60, &time_struct);

    // Check to see if last char of pathStr = '/' add it as folder, else as a
    // file
    const int32 path_length = path_string.Length() - 1;
    if (path_length >= 0 && path_string[path_length] == '/') {
      entries_list_.AddItem(new ArchiveEntry(
          true, path_string.String(), size_str.data(), packed_str.data(),
          date_str.data(), time_value, method_str.data(), crc_str.data()));
    } else {
      entries_list_.AddItem(new ArchiveEntry(
          false, path_string.String(), size_str.data(), packed_str.data(),
          date_str.data(), time_value, method_str.data(), crc_str.data()));
    }

    more = fgets(line_string.data(), len, fp) != nullptr;
  }

  return bzr_done;
}

status_t ZipArchiver::open(entry_ref* ref, Message* file_list) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  pipe_mgr_.flush_args();
  pipe_mgr_ << unzip_path_.data() << "-v" << "-q" << archive_path_.Path();

  if (file_list != nullptr) {
    int32 count = 0;
    count = count_paths(file_list);

    for (int32 i = --count; i >= 0; i--) {
      if (const char* path = path_at(file_list, i); path != nullptr) {
        pipe_mgr_ << supress_wildcards(path);
      }
    }
  }

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle unzip unloadable error here
  }

  status_t exit_code = 0;
  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  exit_code = read_open(out);

  fclose(out);

  err = fdopen(errdes[0], "r");
  exit_code = Archiver::read_err_stream(err, ":  zipfile is empty");
  fclose(err);

  return exit_code;
}

status_t ZipArchiver::extract(entry_ref* ref_to_dir, Message* message,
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
  pipe_mgr_ << unzip_path_.data();
  // NewGUI port: Haiku's unzip junks the file attributes with -J when "Extract
  // attributes" is off; Info-ZIP's unzip on Linux has no -J (it fails on it)
  // and never restores Haiku's attributes, so the setting changes nothing here
  pipe_mgr_ << "-o";

  // For normal quick-extraction i.e. with no Progressbar don't junk directories
  if (!is_marked(dir_extract_label) && progress != nullptr) {
    pipe_mgr_ << "-j";
  }

  if (progress != nullptr)  // Use extract options only when user is NOT viewing
  {
    if (is_marked(no_overwrite_label)) {
      pipe_mgr_ << "-n";
    } else if (is_marked(update_label)) {
      pipe_mgr_ << "-u";
    } else if (is_marked(update_only_label)) {
      pipe_mgr_ << "-f";
    }
  }

  pipe_mgr_ << archive_path_.Path() << "-d" << dir_path.Path();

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
    return B_ERROR;  // Handle unzip unloadable error here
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

status_t ZipArchiver::read_extract(FILE* fp, Messenger* progress,
                                   const volatile bool* cancel) {
  // Reads output of unzip while extracting files and updates progress window
  // (thru messenger)
  std::array<char, 728> line_string{};

  while (fgets(line_string.data(), 727, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    // The following -2 is because we somehow get 2 characters extra after
    // filename (NewGUI port: unzip ends the name with two spaces before the
    // line break; a shorter line is no name)
    const size_t line_length = strlen(line_string.data());
    line_string[line_length >= 3 ? line_length - 3 : 0] = '\0';

    // Later must handle "error" and "file #no: error at offset" strings in
    // unzip output
    if (strncmp(line_string.data(), "  inflating:", 12) == 0 ||
        strncmp(line_string.data(), " extracting:", 12) == 0 ||
        strncmp(line_string.data(), "    linking:", 12) == 0) {
      send_progress(progress, leaf_from_path(line_string.data()));
    }
  }

  return bzr_done;
}

status_t ZipArchiver::test(char*& output_str, Messenger* progress,
                           volatile bool* cancel) {
  // Setup the archive testing process
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return bzr_archive_path_init_error;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << unzip_path_.data() << "-t" << archive_path_.Path();

  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle unzip unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(outdes[1]);
  out = fdopen(outdes[0], "r");
  const status_t exit_code = read_test(out, output_str, progress, cancel);
  fclose(out);

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  return exit_code;
}

status_t ZipArchiver::read_test(FILE* fp, char*& output_str,
                                Messenger* progress,
                                const volatile bool* cancel) {
  // Simply read the entire output of the test process and dump it to the error
  // window (though it need not be an error, it will simply report the output of
  // unzip -t
  status_t exit_code = bzr_errstream_found;
  std::array<char, 999> line_string{};
  int32 line_count = -1;
  BString full_output_str;

  bool err_flag = false;

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    strip_newline(line_string.data());
    full_output_str << line_string.data() << "\n";
    line_count++;

    // Skip first line which contains Archive: <path of archive> | We don't need
    // this here
    if (line_count > 0) {
      char* testing_str = line_string.data();
      testing_str += count_chars_in_front(testing_str, ' ');

      if (strncmp(testing_str, "testing:", 8) == 0) {
        // The format of testingStr is now "testing: path-here    OK"
        // Number of spaces between path and OK is 3, so simply
        // remove "OK" and "testing: ", then parse out just the filename from
        // path
        BString path_str = testing_str;
        path_str.RemoveLast("OK");
        path_str.RemoveLast("   ");
        trim_trailing_spaces(path_str);

        if (path_str.ByteAt(path_str.Length() - 1) != '/') {
          send_progress(progress,
                        final_path_component(text_after(path_str.String(), 9)));
        }
      } else if (strncmp(testing_str, "No errors detected in", 21) == 0 &&
                 !err_flag) {
        // Must be the last line if no error && no errors detected before (ie
        // errFlag = false)
        exit_code = bzr_done;
      } else {
        // Special checks: an empty zip, and "No errors" in the end (sometimes
        // comments may cause bzr_errstream_found, but if in the end it says "No
        // errors" the file is OKAY)
        if ((strstr(testing_str, "zipfile is empty") != nullptr) ||
            (strstr(testing_str, "No errors detected in compressed data of") !=
             nullptr)) {
          exit_code = bzr_done;
          continue;
        }  // uh oh! something wrong - set error found flag to true
        err_flag = true;
        exit_code = bzr_errstream_found;
      }
    }
  }

  output_str = new char[static_cast<size_t>(full_output_str.Length()) + 1];
  strcpy(output_str, full_output_str.String());

  return exit_code;
}

status_t ZipArchiver::get_comment(char*& comment_str) {
  // Setup the comment retrieving process
  BString comment_string;
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    comment_str = nullptr;
    return bzr_archive_path_init_error;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << unzip_path_.data() << "-qq" << "-z" << archive_path_.Path();

  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    comment_str = nullptr;  // Handle unzip unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(outdes[1]);
  out = fdopen(outdes[0], "r");
  read_stream(out, comment_string);
  fclose(out);

  comment_str = new char[static_cast<size_t>(comment_string.Length()) + 1];
  strcpy(comment_str, comment_string.String());

  return bzr_done;
}

status_t ZipArchiver::set_comment(char* comment_str,
                                  const char* temp_dir_path) {
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    comment_str = nullptr;
    return bzr_archive_path_init_error;
  }

  // Make zipnote write the existing comments out to the temp file in temp dir
  BString output_string;
  BString temp_file_path = temp_dir_path;
  temp_file_path << "/" << archive_path_.Leaf() << "_bzr_.txt";

  pipe_mgr_.flush_args();
  pipe_mgr_ << zipnote_path_.data() << archive_path_.Path();

  FILE* out = nullptr;
  std::array<int, 2> outdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle unzip unloadable error here
  }

  resume_thread(tid);
  close(outdes[1]);

  // Read the current comment (if any) into outputString
  out = fdopen(outdes[0], "r");
  read_stream(out, output_string);
  fclose(out);

  // Replace outputString (current comment) with new comment
  const char* unique_id_line = "@ (zip file comment below this line)";
  const int32 index = output_string.FindLast(unique_id_line);
  if (index != 0) {
    output_string.Remove(index, output_string.Length() - index);
  }

  output_string << unique_id_line << "\n" << comment_str;

  // Write the new comment file back to the temp file
  std::fstream file_stream(temp_file_path.String(), std::ios::out);
  if (file_stream) {
    file_stream << output_string.String();
  }

  file_stream.close();

  // Make zipnote write to the zipfile from the temp file, which it reads from
  // stdin. NewGUI port: Haiku's version ran "zipnote -w <archive> < <file>"
  // with system(), which a quote or $(...) in the archive's name turned into
  // other commands; the file is the child's stdin now
  pipe_mgr_.flush_args();
  pipe_mgr_ << zipnote_path_.data() << "-w" << archive_path_.Path();
  pipe_mgr_.set_input_file(temp_file_path.String());
  pipe_mgr_.pipe();
  pipe_mgr_.flush_args();

  return bzr_done;
}

bool ZipArchiver::supports_comment() const {
  // First let us check if the system has "zipnote" binary - this is what we
  // will use to WRITE comments to a zipfile - reading of comments from an
  // existing zip file will be done using unzip itself
  return strlen(zipnote_path_.data()) > 0;
}

bool ZipArchiver::supports_folder_entity() const {
  // This means zip binary will not delete entire folders given the folder name,
  // we need to be passed either a wildcard like folder/* or each entry inside
  // the folder
  return false;
}

status_t ZipArchiver::add(bool create_mode, const char* relative_path,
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

  const std::string level = std::format("-{}", ratio_menu->find_marked_index());
  pipe_mgr_ << zip_path_.data() << "-y" << level.c_str();
  if (is_marked(dir_recurse_label)) {
    pipe_mgr_ << "-r";
  }

  pipe_mgr_ << archive_path_.Path();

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

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};

  if (relative_path != nullptr) {
    pipe_mgr_.set_working_directory(relative_path);
  }

  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle zip unloadable error here
  }

  resume_thread(tid);
  close(errdes[1]);
  close(outdes[1]);

  const BString output_str;
  out = fdopen(outdes[0], "r");
  status_t exit_code = read_add(out, added_paths, progress, cancel);
  if (exit_code != bzr_cancel_archiver) {
    err = fdopen(errdes[0], "r");
    exit_code = Archiver::read_err_stream(
        err, "zip warning: couldn't write complete file type");
    fclose(err);
  }
  fclose(out);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t ZipArchiver::read_add(FILE* fp, Message* added_paths,
                               Messenger* progress,
                               const volatile bool* cancel) {
  // Read output while adding files to archive
  status_t exit_code = bzr_done;
  std::array<char, 999> line_string{};

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    strip_newline(line_string.data());
    if (strncmp(line_string.data(), "  adding:", 9) == 0 ||
        strncmp(line_string.data(), "updating:", 9) == 0) {
      BString file_path = text_after(line_string.data(), 10);
      const int32 open_brace_index = file_path.FindLast('(');
      if (open_brace_index != B_ERROR) {
        file_path.Remove(open_brace_index - 1,
                         file_path.Length() - open_brace_index + 1);
      }

      const char* file_name = final_path_component(file_path.String());

      // Don't update progress bar for folders
      if (file_name[0] != '\0' && file_name[strlen(file_name) - 1] != '/' &&
          (progress != nullptr)) {
        send_progress(progress, file_name);
      }

      (void)added_paths->add_string(path_field, file_path.String());
    }
  }

  return exit_code;
}

status_t ZipArchiver::delete_files(char*& output_str, Message* message,
                                   Messenger* progress, volatile bool* cancel) {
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
  pipe_mgr_ << zip_path_.data() << archive_path_.Path() << "-d";

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << supress_wildcard_set(path_string);
    }
    // Use SupressWildcardSet (which does not suppress * character as zip needs
    // * to delete folders fully)
  }

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle unzip unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  status_t exit_code = read_delete(out, output_str, progress, cancel);
  if (exit_code != bzr_cancel_archiver) {
    err = fdopen(errdes[0], "r");
    BString err_content;
    Archiver::read_stream(err, err_content);
    if (err_content.Length() > 1) {
      if (err_content.FindFirst("zip warning: zip file empty\n") < 0 &&
          err_content.FindFirst(
              "zip warning: couldn't write complete file type") < 0) {
        exit_code = bzr_errstream_found;
      }
    }

    fclose(err);
  }
  fclose(out);

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t ZipArchiver::read_delete(FILE* fp, char*& /*outputStr*/,
                                  Messenger* progress,
                                  const volatile bool* cancel) {
  std::array<char, 999> line_string{};
  BString full_str;

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    strip_newline(line_string.data());
    full_str.Append(line_string.data());

    // Later must handle "error" and "file #no: error at offset" strings in
    // unzip output. We shall do this as soon as we get an erroraneous zip file.
    // If we code this now, we can't test it
    if (strncmp(line_string.data(), "deleting:", 9) == 0) {
      send_progress(progress,
                    final_path_component(text_after(line_string.data(), 9)));
    }
  }

  return bzr_done;
}

status_t ZipArchiver::create(BPath* archive_path, const char* rel_path,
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
  }

  return result;
}

void ZipArchiver::build_default_menu() {
  std::unique_ptr<widgets::MenuItem> item;

  set_settings_menu(std::make_unique<widgets::Menu>(type_str_));

  // Build the compression-level sub-menu (sorry we can't avoid using english
  // strings here)
  auto ratio_menu = std::make_unique<widgets::Menu>(compression_level_label);
  ratio_menu->set_radio_mode(true);

  for (const char* level :
       {level0_label, level1_label, level2_label, level3_label, level4_label,
        level5_label, level6_label, level7_label, level8_label, level9_label}) {
    ratio_menu->add_item(std::make_unique<widgets::MenuItem>(level, nullptr));
  }

  ratio_menu->find_item(level9_label)->set_marked(true);

  // Build the "While adding" sub-menu
  auto add_menu = std::make_unique<widgets::Menu>(adding_label);
  add_menu->set_radio_mode(false);

  item = std::make_unique<widgets::MenuItem>(
      archive_attribs_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(true);
  add_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      dir_recurse_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(true);
  add_menu->add_item(std::move(item));

  // Build the extract sub-menu
  auto extract_menu = std::make_unique<widgets::Menu>(extracting_label);
  extract_menu->set_radio_mode(false);

  item = std::make_unique<widgets::MenuItem>(
      extract_attribs_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(true);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      dir_extract_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(true);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      no_overwrite_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(false);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      update_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(false);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      update_only_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(false);
  extract_menu->add_item(std::move(item));

  // Add sub-menus to settings menu
  settings_menu_->add_item(std::move(ratio_menu));
  settings_menu_->add_item(std::move(add_menu));
  settings_menu_->add_item(std::move(extract_menu));
}

// NewGUI port: in place of the add-on's load_archiver() (see archivers.cpp)
Archiver* new_zip_archiver() { return new ZipArchiver(); }

}  // namespace beezer::details
