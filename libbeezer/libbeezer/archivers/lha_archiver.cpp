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

#include <libbeezer/archivers/lha_archiver.hpp>

#include <libbeezer/app_utils.hpp>
#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers/factories.hpp>
#include <libbeezer/archivers/lha_strings.hpp>
#include <libbeezer/archivers/scan_fields.hpp>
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

#include <array>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include <linux/limits.h>
#include <stdio.h>   // NOLINT(modernize-deprecated-headers): POSIX's fdopen()
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's realpath()
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <strings.h>
#include <unistd.h>

namespace beezer::details {

namespace {

// The program of the format, searched in PATH
constexpr const char* lha_program = "lha";

}  // namespace

LhaArchiver::LhaArchiver() {
  // The list of supported mimetypes by this add-on, note the first (index 0)
  // mime-type in the list will be the one that will be used while creating
  // files using this add-on
  mime_list_.AddItem(strdup("application/x-lzh"));
  mime_list_.AddItem(strdup("application/x-lharc"));
  mime_list_.AddItem(strdup("application/lzh"));
  mime_list_.AddItem(strdup("application/lharc"));
  set_archive_type("lha");
  set_archive_extension(".lzh");

  error_ = bzr_done;
  // Detect lha binary
  if (!is_binary_found(lha_path_.data(), lha_program)) {
    error_ = bzr_binary_missing;
    return;
  }

  // NewGUI port: lhasa, whose lha (a link to lhasa) cannot make or change
  // archives
  std::array<char, PATH_MAX> real_path{};
  if (realpath(lha_path_.data(), real_path.data()) != nullptr) {
    const char* leaf = strrchr(real_path.data(), '/');
    extract_only_ =
        strncmp(leaf != nullptr ? leaf + 1 : real_path.data(), "lhasa", 5) == 0;
  }
}

bool LhaArchiver::can_create_archives() const { return !extract_only_; }

bool LhaArchiver::can_add_files() const { return !extract_only_; }

bool LhaArchiver::can_delete_files() const { return !extract_only_; }

status_t LhaArchiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  std::array<char, len> line_string{};
  std::array<char, len> perm_str{};
  std::array<char, len> size_str{};
  std::array<char, len> uidgid_str{};
  std::array<char, len> method_str{};
  std::array<char, len> packed_str{};
  std::array<char, len> ratio_str{};
  std::array<char, len> day_str{};
  std::array<char, len> month_str{};
  std::array<char, len> year_str{};
  std::array<char, len> hour_str{};
  std::array<char, len> minute_str{};
  std::array<char, len> second_str{};
  std::array<char, 90> date_str{};
  std::array<char, len> crc_str{};
  std::array<char, len> path_str{};
  // NewGUI port: every field as long as a line, so that no field of a line
  // overruns its buffer (Haiku's fixed sizes were overrun by a long name or
  // size), and empty when scan_fields() does not reach it

  // Lha doesn't report the time for files (only date) hence we use the
  // modification time of the archive along with the corresponding date reported
  // by lha
  time_t mod_time = 0;
  tm mod_tm{};
  const BEntry archive_entry(archive_path_.Path(), true);
  archive_entry.GetModificationTime(&mod_time);
  localtime_r(&mod_time, &mod_tm);
  *std::format_to_n(hour_str.data(), hour_str.size() - 1, "{}", mod_tm.tm_hour)
       .out = '\0';
  *std::format_to_n(minute_str.data(), minute_str.size() - 1, "{}",
                    mod_tm.tm_min)
       .out = '\0';
  *std::format_to_n(second_str.data(), second_str.size() - 1, "{}",
                    mod_tm.tm_sec)
       .out = '\0';

  // NewGUI port: the loops end when fgets() reads nothing (Haiku's version went
  // on with the last line, or with an uninitialized one for an empty listing,
  // until feof())
  bool more = fgets(line_string.data(), len, fp) != nullptr;
  while (more && (strstr(line_string.data(), "----------") == nullptr)) {
    more = fgets(line_string.data(), len, fp) != nullptr;
  }

  more = more && fgets(line_string.data(), len, fp) != nullptr;

  while (more && (strstr(line_string.data(), "----------") == nullptr)) {
    strip_newline(line_string.data());

    if (strncmp(line_string.data(), "[generic]", 9) == 0) {
      clear_fields({perm_str.data(), size_str.data(), uidgid_str.data(),
                    method_str.data(), packed_str.data(), ratio_str.data(),
                    day_str.data(), month_str.data(), year_str.data(),
                    hour_str.data(), minute_str.data(), second_str.data(),
                    crc_str.data(), path_str.data()});
      scan_fields(
          line_string.data(),
          "%[^ ] %[0-9] %[0-9] %[^ ] %[^ ] %[^ ] %[^ ] %[^ ] %[^ ]%[^\n]",
          {perm_str, packed_str, size_str, ratio_str, method_str, crc_str,
           month_str, day_str, year_str, path_str});
    } else {
      clear_fields({perm_str.data(), size_str.data(), uidgid_str.data(),
                    method_str.data(), packed_str.data(), ratio_str.data(),
                    day_str.data(), month_str.data(), year_str.data(),
                    hour_str.data(), minute_str.data(), second_str.data(),
                    crc_str.data(), path_str.data()});
      scan_fields(
          line_string.data(),
          "%[^ ] %[^ ] %[0-9] %[0-9] %[^ ] %[^ ] %[^ ] %[^ ] %[0-9] %[^ "
          "]%[^\n]",
          {perm_str, uidgid_str, packed_str, size_str, ratio_str, method_str,
           crc_str, month_str, day_str, year_str, path_str});
    }

    // Workaround bug fix for files/folder with space before them
    BString path_string = path_str.data();
    path_string.Remove(0, 1);

    BString month_str_correct;
    month_str_correct << month_str_to_num(month_str.data());

    // Stupid lha! for directories and some other files reports time in-place of
    // year, fix that with current system year
    if (strstr(year_str.data(), ":") != nullptr) {
      *std::format_to_n(year_str.data(), year_str.size() - 1, "{}",
                        mod_tm.tm_year)
           .out = '\0';
    }

    struct tm time_struct{};
    time_t time_value = 0;
    make_time(&time_struct, &time_value, day_str.data(),
              month_str_correct.String(), year_str.data(), hour_str.data(),
              minute_str.data(), second_str.data());
    format_date(date_str.data(), 60, &time_struct);

    // Check to see if last char of pathStr = '/' add it as folder, else as a
    // file
    const int32 path_length = path_string.Length() - 1;
    if ((path_length >= 0 && path_string[path_length] == '/') ||
        perm_str[0] == 'd') {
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

status_t LhaArchiver::open(entry_ref* ref, Message* /*fileList*/) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  pipe_mgr_.flush_args();
  pipe_mgr_ << lha_path_.data() << "-v" << archive_path_.Path();

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle lha unloadable error here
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

status_t LhaArchiver::extract(entry_ref* ref_to_dir, Message* message,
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
  BString combo_arg = "-xfw=";
  combo_arg << dir_path.Path();

  pipe_mgr_.flush_args();
  pipe_mgr_ << lha_path_.data() << combo_arg.String() << archive_path_.Path();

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
    return B_ERROR;  // Handle lha unloadable error here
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

status_t LhaArchiver::read_extract(FILE* fp, Messenger* progress,
                                   const volatile bool* cancel) {
  // Reads output of lha while extracting files and updates progress window
  // (thru messenger)
  std::array<char, 928> line_string{};
  BString buf;

  while (fgets(line_string.data(), 927, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    strip_newline(line_string.data());
    buf = line_string.data();
    const int32 found = buf.FindLast("- Melting  :");

    // Don't report making of directories (only files)
    if (found > 0) {
      buf.Truncate(found - 1);
      send_progress(progress, leaf_from_path(buf.String()));
    }
  }

  return bzr_done;
}

status_t LhaArchiver::test(char*& output_str, Messenger* progress,
                           volatile bool* cancel) {
  // Setup the archive testing process
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return bzr_archive_path_init_error;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << lha_path_.data() << "-t" << archive_path_.Path();

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle lha unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(outdes[1]);
  out = fdopen(outdes[0], "r");
  status_t exit_code = read_test(out, output_str, progress, cancel);
  close(errdes[1]);
  if (exit_code != bzr_cancel_archiver) {
    err = fdopen(errdes[0], "r");
    BString err_stream_content;
    Archiver::read_stream(err, err_stream_content);
    if (err_stream_content.Length() > 0) {
      exit_code = bzr_errstream_found;
    }

    fclose(out);
    fclose(err);

    if (exit_code == bzr_errstream_found) {
      BString out_str = output_str;
      delete[] output_str;
      out_str << "\n" << err_stream_content << "\n";
      output_str = new char[strlen(out_str.String()) + 1];
      strcpy(output_str, out_str.String());
    }
  }

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  return exit_code;
}

status_t LhaArchiver::read_test(FILE* fp, char*& output_str,
                                Messenger* progress,
                                const volatile bool* cancel) {
  // Simply read the entire output of the test process and dump it to the error
  // window (though it need not be an error, it will simply report the output of
  // lha -t
  status_t exit_code = bzr_done;
  BString full_output_str;

  while (true) {
    BString buf;
    int c = 0;
    while (true) {
      c = fgetc(fp);
      if (c == EOF || c == '\r' || c == '\n') {
        break;
      }
      buf << (char)c;
    }
    if (c == EOF) {
      break;
    }

    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      full_output_str << buf.String() << "\n";
      const int32 found = buf.FindLast("- Tested");

      if (found > 0) {
        buf.Truncate(found - 1);
        send_progress(progress, leaf_from_path(buf.String()));
      }
    }
  }

  output_str = new char[static_cast<size_t>(full_output_str.Length()) + 1];
  strcpy(output_str, full_output_str.String());

  return exit_code;
}

bool LhaArchiver::supports_folder_entity() const {
  // This means lha binary will not delete entire folders given the folder name,
  // we need to be passed either a wildcard like folder/* or each entry inside
  // the folder
  return false;
}

bool LhaArchiver::can_partially_open() const {
  // Here is why we cannot partially open - the lha binary does NOT report
  // adding of folders (or its content) when both files & folders are being
  // added, hence we need to reload each time - oh well
  return false;
}

status_t LhaArchiver::add(bool /*createMode*/, const char* relative_path,
                          Message* message, Message* added_paths,
                          Messenger* progress, volatile bool* cancel) {
  // NewGUI port: lhasa cannot
  if (extract_only_) {
    return bzr_not_supported;
  }

  // Don't EVER check if archive exist (FOR LHA ONLY) this is because when all
  // files from an open lha ark are deleted, (lha binary) deletes the archive
  // itself
  pipe_mgr_.flush_args();
  widgets::Menu* ratio_menu = settings_menu_->find_item(level0_label)->menu();

  BString buf = "-a";
  if (is_marked(generic_ark_label)) {
    buf << "g";
  }

  const std::string level = std::format("{}", ratio_menu->find_marked_index());
  buf << level.c_str();
  pipe_mgr_ << lha_path_.data() << buf.String() << archive_path_.Path();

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
    return B_ERROR;  // Handle lha unloadable error here
  }

  resume_thread(tid);
  close(errdes[1]);
  close(outdes[1]);

  const BString output_str;
  out = fdopen(outdes[0], "r");
  status_t exit_code = read_add(out, added_paths, progress, cancel);
  if (exit_code != bzr_cancel_archiver) {
    err = fdopen(errdes[0], "r");
    exit_code = Archiver::read_err_stream(err);
    fclose(err);
  }
  fclose(out);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  set_mime_type();
  return exit_code;
}

status_t LhaArchiver::read_add(FILE* fp, Message* added_paths,
                               Messenger* progress,
                               const volatile bool* cancel) {
  // Read output while adding files to archive
  status_t exit_code = bzr_done;

  while (true) {
    BString buf;
    int c = 0;
    while (true) {
      c = fgetc(fp);
      if (c == EOF || c == '\r' || c == '\n') {
        break;
      }
      buf << (char)c;
    }
    if (c == EOF) {
      break;
    }

    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      const int32 found = buf.FindLast("- Frozen(");
      if (found > 0) {
        buf.Truncate(found - 1);
        (void)added_paths->add_string(path_field, buf.String());
        send_progress(progress, leaf_from_path(buf.String()));
      }
    }
  }

  return exit_code;
}

status_t LhaArchiver::delete_files(char*& output_str, Message* message,
                                   Messenger* progress, volatile bool* cancel) {
  // NewGUI port: lhasa cannot
  if (extract_only_) {
    return bzr_not_supported;
  }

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
  pipe_mgr_ << lha_path_.data() << "-d" << archive_path_.Path();

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << supress_wildcard_set(path_string);
    }
    // Use SupressWildcardSet (which does not suppress * character as lha needs
    // * to delete folders fully)
  }

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle lha unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  status_t exit_code = read_delete(out, output_str, progress, cancel);
  if (exit_code != bzr_cancel_archiver) {
    err = fdopen(errdes[0], "r");
    exit_code = Archiver::read_err_stream(err);
    fclose(err);
  }
  fclose(out);

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  set_mime_type();
  return exit_code;
}

status_t LhaArchiver::read_delete(FILE* fp, char*& /*outputStr*/,
                                  Messenger* progress,
                                  const volatile bool* cancel) {
  const int32 len = B_PATH_NAME_LENGTH + sizeof("Delete ") - 1 + 2;
  std::array<char, len> line_string{};

  while (fgets(line_string.data(), len - 1, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    strip_newline(line_string.data());
    if (strncmp(line_string.data(), "delete ", 7) == 0) {
      send_progress(progress,
                    final_path_component(text_after(line_string.data(), 7)));
    }
  }

  return bzr_done;
}

status_t LhaArchiver::create(BPath* archive_path, const char* rel_path,
                             Message* file_list, Message* added_paths,
                             Messenger* progress, volatile bool* cancel) {
  // NewGUI port: lhasa cannot
  if (extract_only_) {
    return bzr_not_supported;
  }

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

int8 LhaArchiver::month_str_to_num(const char* month) {
  // Converts "Jan", "Feb" etc to 1, 2 etc.
  if (strcasecmp(month, "Jan") == 0) {
    return 1;
  }
  if (strcasecmp(month, "Feb") == 0) {
    return 2;
  }
  if (strcasecmp(month, "Mar") == 0) {
    return 3;
  }
  if (strcasecmp(month, "Apr") == 0) {
    return 4;
  }
  if (strcasecmp(month, "May") == 0) {
    return 5;
  }
  if (strcasecmp(month, "Jun") == 0) {
    return 6;
  }
  if (strcasecmp(month, "Jul") == 0) {
    return 7;
  }
  if (strcasecmp(month, "Aug") == 0) {
    return 8;
  }
  if (strcasecmp(month, "Sep") == 0) {
    return 9;
  }
  if (strcasecmp(month, "Oct") == 0) {
    return 10;
  }
  if (strcasecmp(month, "Nov") == 0) {
    return 11;
  }
  if (strcasecmp(month, "Dec") == 0) {
    return 12;
  }

  return 1;
}

void LhaArchiver::build_default_menu() {
  std::unique_ptr<widgets::MenuItem> item;

  set_settings_menu(std::make_unique<widgets::Menu>(type_str_));

  // Build the header-level sub-menu
  auto ratio_menu = std::make_unique<widgets::Menu>(header_level_label);
  ratio_menu->set_radio_mode(true);

  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level0_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level1_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level2_label, nullptr));

  ratio_menu->find_item(level2_label)->set_marked(true);

  // Build the "Other options" sub-menu
  auto other_menu = std::make_unique<widgets::Menu>(other_options_label);
  other_menu->set_radio_mode(false);

  item = std::make_unique<widgets::MenuItem>(
      generic_ark_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(false);
  other_menu->add_item(std::move(item));

  // Add sub-menus to settings menu
  settings_menu_->add_item(std::move(ratio_menu));
  settings_menu_->add_item(std::move(other_menu));
}

void LhaArchiver::set_mime_type() {
  // It seems the lha binary resets the mime-type of archives to
  // "application/octet-stream", after operations such as delete, add, create -
  // this function sets it back to the correct type
  BNode node(archive_path_.Path());
  if (node.InitCheck() == B_OK) {
    BNodeInfo node_info(&node);
    node_info.SetType(static_cast<const char*>(mime_list_.ItemAtFast(0L)));
  }
}

// NewGUI port: in place of the add-on's load_archiver() (see archivers.cpp)
Archiver* new_lha_archiver() { return new LhaArchiver(); }

}  // namespace beezer::details
