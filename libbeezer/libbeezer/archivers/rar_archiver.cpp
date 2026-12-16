/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011-2015 Chris Roberts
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

#include <libbeezer/archivers/rar_archiver.hpp>

#include <libbeezer/app_utils.hpp>
#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers/factories.hpp>
#include <libbeezer/archivers/rar_strings.hpp>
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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <utility>

#include <stdio.h>   // NOLINT(modernize-deprecated-headers): POSIX's fdopen()
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <unistd.h>

namespace beezer::details {

namespace {

// The program of the format, searched in PATH
constexpr const char* unrar_program = "unrar";

}  // namespace

RarArchiver::RarArchiver() {
  // The list of supported mimetypes by this add-on, note the first (index 0)
  // mime-type in the list will be the one that will be used while creating
  // files using this add-on
  password_required_ = false;
  mime_list_.AddItem(strdup("application/x-rar"));
  mime_list_.AddItem(strdup("application/x-rar-compressed"));
  mime_list_.AddItem(strdup("application/rar"));
  set_archive_type("rar");
  set_archive_extension(".rar");

  error_ = bzr_done;

  // Detect rar binary
  if (!is_binary_found(unrar_path_.data(), unrar_program)) {
    error_ = bzr_binary_missing;
    return;
  }
}

bool RarArchiver::merge_volume_duplicate(const char* path, const char* ratio,
                                         const char* packed) {
  bool is_dup = false;
  for (int i = 0; i < entries_list_.CountItems(); i++) {
    auto* entry = static_cast<ArchiveEntry*>(entries_list_.ItemAt(i));
    if (strcmp(path, entry->path_str) != 0) {
      continue;
    }
    is_dup = true;
    // Files that span multiple volumes show a ratio of -->, <->, or <--
    // Recalculate the packed size and ratio
    if (ratio[1] == '-') {
      // NewGUI port: the sum in a string of its own (Haiku's version wrote it
      // over the old one, which a longer sum overran), unsigned so that it
      // cannot overflow
      const std::string sum =
          std::to_string(strtoull(entry->packed_str, nullptr, 10) +
                         strtoull(packed, nullptr, 10));
      free(entry->packed_str);
      entry->packed_str = strdup(sum.c_str());
      entry->recalculate_ratio();
    }
  }
  return is_dup;
}

status_t RarArchiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  std::array<char, len> line_string{};
  std::array<char, len> size_str{};
  std::array<char, len> packed_str{};
  std::array<char, len> ratio_str{};
  std::array<char, len> day_str{};
  std::array<char, len> perm_str{};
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

  bool parse_line = false;
  // NewGUI port: ends when fgets() reads nothing (Haiku's version parsed the
  // last line again)
  while (fgets(line_string.data(), len, fp) != nullptr) {
    if (strstr(line_string.data(), "--------") != nullptr) {
      parse_line = !parse_line;
    } else if (parse_line) {
      strip_newline(line_string.data());
      clear_fields({size_str.data(), packed_str.data(), ratio_str.data(),
                    day_str.data(), perm_str.data(), month_str.data(),
                    year_str.data(), hour_str.data(), minute_str.data(),
                    crc_str.data(), path_str.data()});
      scan_fields(
          line_string.data(),
          " %[^ ] %[0-9] %[0-9] %[^ ] %[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9] "
          "%[^ ] %[^\n]",
          {perm_str, size_str, packed_str, ratio_str, day_str, month_str,
           year_str, hour_str, minute_str, crc_str, path_str});

      struct tm time_struct{};
      time_t time_value = 0;
      make_time(&time_struct, &time_value, day_str.data(), month_str.data(),
                year_str.data(), hour_str.data(), minute_str.data(), "00");
      format_date(date_str.data(), 90, &time_struct);

      if (perm_str[0] == '*') {
        password_required_ = true;
      }

      // Check to see if pathStr is as folder, else add it as a file
      bool is_dir = false;
      BString path_string = path_str.data();
      // workaround odd spacing in the output of unrar
      // hopefully it doesn't actually begin/end in a space
      path_string.Trim();

      if (strstr(perm_str.data(), "D") != nullptr || perm_str[0] == 'd') {
        // Critical we add '/' for empty folders as rar doesn't report folder
        // names with '/'
        path_string << '/';
        is_dir = true;
      }

      // Filter duplicates from multipart volume listings
      const bool is_dup = merge_volume_duplicate(
          path_string.String(), ratio_str.data(), packed_str.data());

      if (!is_dup) {
        entries_list_.AddItem(new ArchiveEntry(
            is_dir, path_string.String(), size_str.data(), packed_str.data(),
            date_str.data(), time_value, "-", crc_str.data()));
      }
    }
  }

  return bzr_done;
}

status_t RarArchiver::open(entry_ref* ref, Message* /*fileList*/) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  pipe_mgr_.flush_args();
  pipe_mgr_ << unrar_path_.data() << "v" << "-c-" << "-v"
            << archive_path_.Path();

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle rar unloadable error here
  }

  status_t exit_code = 0;
  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  out = fdopen(outdes[0], "r");
  exit_code = read_open(out);

  fclose(out);

  err = fdopen(errdes[0], "r");
  exit_code = Archiver::read_err_stream(err, "- the file header is corrupt");
  fclose(err);

  return exit_code;
}

status_t RarArchiver::extract(entry_ref* ref_to_dir, Message* message,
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
  pipe_mgr_ << unrar_path_.data() << "x" << "-idp" << "-c-";

  if (progress !=
      nullptr)  // Only enable extract options when user is NOT viewing
  {
    if (is_marked(no_overwrite_label)) {
      pipe_mgr_ << "-o-";
    } else if (is_marked(update_label)) {
      pipe_mgr_ << "-u";
    } else if (is_marked(freshen_label)) {
      pipe_mgr_ << "-f";
    } else {
      pipe_mgr_ << "-o+";
    }
  } else {
    pipe_mgr_ << "-o+";
  }

  if (is_marked(keep_broken_label)) {
    pipe_mgr_ << "-kb";
  }

  if (!is_marked(process_attributes_label)) {
    pipe_mgr_ << "-ee";
  }

  if (password().Length() > 0) {
    pipe_mgr_ << ((BString) "-p" << password());
  } else {
    pipe_mgr_ << "-p-";
  }

  pipe_mgr_ << archive_path_.Path();

  int32 i = 0L;
  for (; i < count; i++) {
    const char* path_string = nullptr;
    path_string = path_at(message, i);
    if (path_string != nullptr) {
      pipe_mgr_ << supress_wildcards(path_string);
    }
  }

  BString dir_str = dir_path.Path();
  dir_str << '/';
  pipe_mgr_ << dir_str.String();

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle rar unloadable error here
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

  err = fdopen(errdes[0], "r");
  BString err_stream_output;
  Archiver::read_stream(err, err_stream_output);
  if (err_stream_output.FindFirst("Encrypted file:  CRC failed in ") > 0) {
    exit_code = bzr_password_error;
  }

  fclose(err);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == bzr_cancel_archiver) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t RarArchiver::read_extract(FILE* fp, Messenger* progress,
                                   const volatile bool* cancel) {
  // Reads output of rar while extracting files and updates progress window
  // (thru messenger)
  std::array<char, 728> line_string{};

  while (fgets(line_string.data(), 727, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      return bzr_cancel_archiver;
    }

    strip_newline(line_string.data());
    if (strncmp(line_string.data(), "Extracting  ", 12) == 0) {
      BString line_str = line_string.data();
      const int32 found = line_str.FindLast("OK");
      line_str.Remove(found, line_str.Length() - found);

      const char* file_name = leaf_from_path(line_str.String());
      if ((file_name != nullptr) && strlen(file_name) > 0) {
        send_progress(progress, file_name);
      }
    }
  }

  return bzr_done;
}

status_t RarArchiver::test(char*& output_str, Messenger* progress,
                           volatile bool* cancel) {
  // Setup the archive testing process
  const BEntry archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return bzr_archive_path_init_error;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << unrar_path_.data() << "t";
  ;

  if (password().Length() > 0) {
    pipe_mgr_ << ((BString) "-p" << password());
  } else {
    pipe_mgr_ << "-p-";
  }

  pipe_mgr_ << "-idp" << archive_path_.Path();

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

status_t RarArchiver::read_test(FILE* fp, char*& output_str,
                                Messenger* progress,
                                const volatile bool* cancel) {
  // Simply read the entire output of the test process and dump it to the error
  // window (though it need not be an error, it will simply report the output of
  // arj -t
  status_t exit_code = bzr_done;
  std::array<char, 999> line_string{};
  int32 line_count = -1;
  BString full_output_str;

  while (fgets(line_string.data(), 998, fp) != nullptr) {
    if ((cancel != nullptr) && *cancel) {
      exit_code = bzr_cancel_archiver;
      break;
    }

    strip_newline(line_string.data());
    full_output_str << line_string.data() << "\n";
    line_count++;

    // Skip first 4 line which contains Archive: <path of archive> | We don't
    // need this here
    if (line_count > 3) {
      char* testing_str = line_string.data();
      testing_str += count_chars_in_front(testing_str, ' ');

      if (strncmp(testing_str, "Testing     ", 12) == 0) {
        // The format of testingStr is now "Testing   path-here    OK"
        // Number of spaces between path and OK is not constant
        BString path_str = testing_str;
        if (path_str.FindLast("OK") < 0) {
          exit_code = bzr_errstream_found;
        }

        path_str.RemoveLast("OK");
        trim_trailing_spaces(path_str);

        if (path_str.ByteAt(path_str.Length() - 1) != '/') {
          send_progress(progress, final_path_component(
                                      text_after(path_str.String(), 12)));
        }
      }
    }
  }

  output_str = new char[static_cast<size_t>(full_output_str.Length()) + 1];
  strcpy(output_str, full_output_str.String());

  return exit_code;
}

bool RarArchiver::supports_comment() const {
  // TODO Rar does support comments but it's going to take some work to parse it
  // out of the unrar listing
  return false;
}

bool RarArchiver::can_partially_open() const {
  // This is because we cannot determine the EXACT added-path because rar
  // reports it with trailing spaces and we have no way of finding what spaces
  // are added by rar and what belong to the end of a filename
  return false;
}

status_t RarArchiver::add(bool /*createMode*/, const char* /*relativePath*/,
                          Message* /*message*/, Message* /*addedPaths*/,
                          Messenger* /*progress*/, volatile bool* /*cancel*/) {
  return bzr_not_supported;
}

status_t RarArchiver::delete_files(char*& /*outputStr*/, Message* /*message*/,
                                   Messenger* /*progress*/,
                                   volatile bool* /*cancel*/) {
  return bzr_not_supported;
}

status_t RarArchiver::create(BPath* /*archivePath*/, const char* /*relPath*/,
                             Message* /*fileList*/, Message* /*addedPaths*/,
                             Messenger* /*progress*/,
                             volatile bool* /*cancel*/) {
  return bzr_not_supported;
}

void RarArchiver::build_default_menu() {
  std::unique_ptr<widgets::MenuItem> item;

  set_settings_menu(std::make_unique<widgets::Menu>(type_str_));

  // Build the "While Extracting" sub-menu
  auto extract_menu = std::make_unique<widgets::Menu>(extracting_label);
  extract_menu->set_radio_mode(true);

  item = std::make_unique<widgets::MenuItem>(always_overwrite_label, nullptr);
  item->set_marked(true);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(no_overwrite_label, nullptr);
  item->set_marked(false);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(update_label, nullptr);
  item->set_marked(false);
  extract_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(freshen_label, nullptr);
  item->set_marked(false);
  extract_menu->add_item(std::move(item));

  // Build the "Other Options" sub-menu
  auto others_menu = std::make_unique<widgets::Menu>(other_options_label);
  others_menu->set_radio_mode(false);

  item = std::make_unique<widgets::MenuItem>(
      process_attributes_label,
      std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(true);
  others_menu->add_item(std::move(item));

  item = std::make_unique<widgets::MenuItem>(
      keep_broken_label, std::make_unique<Message>(bzr_menuitem_selected));
  item->set_marked(false);
  others_menu->add_item(std::move(item));

  // Add sub-menus to settings menu
  settings_menu_->add_item(std::move(extract_menu));
  settings_menu_->add_item(std::move(others_menu));
}

void RarArchiver::set_mime_type() {
  // It seems the lha binary resets the mime-type of archives to
  // "application/octet-stream", after operations such as delete, add, create -
  // this function sets it back to the correct type
  BNode node(archive_path_.Path());
  if (node.InitCheck() == B_OK) {
    BNodeInfo node_info(&node);
    node_info.SetType(static_cast<const char*>(mime_list_.ItemAtFast(0L)));
  }
}

bool RarArchiver::needs_temp_directory() const {
  // The comments need temp directory
  return true;
}

bool RarArchiver::supports_password() const { return true; }

bool RarArchiver::can_delete_files() const { return false; }

bool RarArchiver::can_create_archives() const {
  // unrar extracts only
  return false;
}

bool RarArchiver::can_add_files() const { return false; }

// NewGUI port: in place of the add-on's load_archiver() (see archivers.cpp)
Archiver* new_rar_archiver() { return new RarArchiver(); }

}  // namespace beezer::details
