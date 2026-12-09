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
#include <libbeezer/archivers/rar_strings.hpp>

#include <Debug.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <NodeInfo.h>
#include <Path.h>
#include <String.h>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <fstream>

#include <malloc.h>
#include <stdlib.h>
#include <unistd.h>

namespace beezer::details {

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

  error_ = BZR_DONE;

  // Detect rar binary
  if (is_binary_found(unrar_path_, BZR_UNARK) == false) {
    error_ = BZR_BINARY_MISSING;
    return;
  }
}

status_t RarArchiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  char line_string[len], size_str[len], packed_str[len], ratio_str[len],
      day_str[len], perm_str[len], month_str[len], year_str[len], hour_str[len],
      minute_str[len], date_str[90], crc_str[len], path_str[len];
  // NewGUI port: every field as long as a line, so that no field of a line
  // overruns its buffer (Haiku's fixed sizes were overrun by a long name or
  // size), and empty when sscanf() does not reach it

  bool parse_line = false;
  // NewGUI port: ends when fgets() reads nothing (Haiku's version parsed the
  // last line again)
  while (fgets(line_string, len, fp) != NULL) {
    if (strstr(line_string, "--------")) {
      parse_line = !parse_line;
    } else if (parse_line) {
      strip_newline(line_string);
      clear_fields({size_str, packed_str, ratio_str, day_str, perm_str,
                    month_str, year_str, hour_str, minute_str, crc_str,
                    path_str});
      sscanf(line_string,
             " %[^ ] %[0-9] %[0-9] %[^ ] %[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9] "
             "%[^ ] %[^\n]",
             perm_str, size_str, packed_str, ratio_str, day_str, month_str,
             year_str, hour_str, minute_str, crc_str, path_str);

      struct tm time_struct;
      time_t time_value;
      make_time(&time_struct, &time_value, day_str, month_str, year_str,
                hour_str, minute_str, "00");
      format_date(date_str, 90, &time_struct);

      if (perm_str[0] == '*') {
        password_required_ = true;
      }

      // Check to see if pathStr is as folder, else add it as a file
      bool is_dir = false;
      BString path_string = path_str;
      // workaround odd spacing in the output of unrar
      // hopefully it doesn't actually begin/end in a space
      path_string.Trim();

      if (strstr(perm_str, "D") != NULL || perm_str[0] == 'd') {
        // Critical we add '/' for empty folders as rar doesn't report folder
        // names with '/'
        path_string << '/';
        is_dir = true;
      }

      // Filter duplicates from multipart volume listings
      bool is_dup = false;
      for (int i = 0; i < entries_list_.CountItems(); i++) {
        ArchiveEntry* entry =
            reinterpret_cast<ArchiveEntry*>(entries_list_.ItemAt(i));
        if (path_string.Compare(entry->path_str) == 0) {
          is_dup = true;
          // Files that span multiple volumes show a ratio of -->, <->, or <--
          // Recalculate the packed size and ratio
          if (ratio_str[1] == '-') {
            // NewGUI port: the sum in a string of its own (Haiku's version
            // wrote it over the old one, which a longer sum overran), unsigned
            // so that it cannot overflow
            char sum[32];
            snprintf(sum, sizeof(sum), "%llu",
                     strtoull(entry->packed_str, NULL, 10) +
                         strtoull(packed_str, NULL, 10));
            free(entry->packed_str);
            entry->packed_str = strdup(sum);
            entry->recalculate_ratio();
          }
        }
      }

      if (!is_dup) {
        entries_list_.AddItem(new ArchiveEntry(is_dir, path_string.String(),
                                               size_str, packed_str, date_str,
                                               time_value, "-", crc_str));
      }
    }
  }

  return BZR_DONE;
}

status_t RarArchiver::open(entry_ref* ref, BMessage* /*fileList*/) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  pipe_mgr_.flush_args();
  pipe_mgr_ << unrar_path_ << "v" << "-c-" << "-v" << archive_path_.Path();

  FILE *out, *err;
  int outdes[2], errdes[2];
  thread_id tid = pipe_mgr_.pipe(outdes, errdes);

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle rar unloadable error here
  }

  status_t exit_code;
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

status_t RarArchiver::extract(entry_ref* ref_to_dir, BMessage* message,
                              BMessenger* progress, volatile bool* cancel) {
  BEntry dir_entry;
  entry_ref dir_ref;

  dir_entry.SetTo(ref_to_dir);
  status_t exit_code = BZR_DONE;
  if (progress)  // Perform output directory checking only when a messenger is
                 // passed
  {
    if (dir_entry.Exists() == false || dir_entry.IsDirectory() == false) {
      return BZR_EXTRACT_DIR_INIT_ERROR;
    }
  }

  BPath dir_path(ref_to_dir);
  BEntry archive_entry(&archive_ref_, true);
  if (archive_entry.Exists() == false) {
    return BZR_ARCHIVE_PATH_INIT_ERROR;
  }

  int32 count = 0L;
  if (message) {
    count = count_paths(message);
    if (count < 0) {
      return BZR_UNKNOWN;
    }
  }

  // Setup argv, fill with selection names if needed
  pipe_mgr_.flush_args();
  pipe_mgr_ << unrar_path_ << "x" << "-idp" << "-c-";

  if (progress)  // Only enable extract options when user is NOT viewing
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
    const char* path_string = NULL;
    path_string = path_at(message, i);
    if (path_string != NULL) {
      pipe_mgr_ << supress_wildcards(path_string);
    }
  }

  BString dir_str = dir_path.Path();
  dir_str << '/';
  pipe_mgr_ << dir_str.String();

  FILE *out, *err;
  int outdes[2], errdes[2];
  thread_id tid = pipe_mgr_.pipe(outdes, errdes);

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle rar unloadable error here
  }

  if (progress) {
    resume_thread(tid);
  } else {
    wait_reading_away(tid, outdes);
  }

  close(errdes[1]);
  close(outdes[1]);

  if (progress) {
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
    exit_code = BZR_PASSWORD_ERROR;
  }

  fclose(err);

  // Send signal to quit archiver only AFTER pipes are closed
  if (exit_code == BZR_CANCEL_ARCHIVER) {
    terminate_thread(tid);
  }

  pipe_mgr_.flush_args();
  return exit_code;
}

status_t RarArchiver::read_extract(FILE* fp, BMessenger* progress,
                                   volatile bool* cancel) {
  // Reads output of rar while extracting files and updates progress window
  // (thru messenger)
  char line_string[728];

  while (fgets(line_string, 727, fp)) {
    if (cancel && *cancel == true) {
      return BZR_CANCEL_ARCHIVER;
    }

    strip_newline(line_string);
    if (strncmp(line_string, "Extracting  ", 12) == 0) {
      BString line_str = line_string;
      int32 found = line_str.FindLast("OK");
      line_str.Remove(found, line_str.Length() - found);

      const char* file_name = leaf_from_path(line_str.String());
      if (file_name && strlen(file_name) > 0) {
        send_progress(progress, file_name);
      }
    }
  }

  return BZR_DONE;
}

status_t RarArchiver::test(char*& output_str, BMessenger* progress,
                           volatile bool* cancel) {
  // Setup the archive testing process
  BEntry archive_entry(&archive_ref_, true);
  if (archive_entry.Exists() == false) {
    output_str = NULL;
    return BZR_ARCHIVE_PATH_INIT_ERROR;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << unrar_path_ << "t";
  ;

  if (password().Length() > 0) {
    pipe_mgr_ << ((BString) "-p" << password());
  } else {
    pipe_mgr_ << "-p-";
  }

  pipe_mgr_ << "-idp" << archive_path_.Path();

  FILE *out, *err;
  int outdes[2], errdes[2];
  thread_id tid = pipe_mgr_.pipe(outdes, errdes);

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = NULL;  // Handle lha unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  close(outdes[1]);
  out = fdopen(outdes[0], "r");
  status_t exit_code = read_test(out, output_str, progress, cancel);
  close(errdes[1]);
  if (exit_code != BZR_CANCEL_ARCHIVER) {
    err = fdopen(errdes[0], "r");
    BString err_stream_content;
    Archiver::read_stream(err, err_stream_content);
    if (err_stream_content.Length() > 0) {
      exit_code = BZR_ERRSTREAM_FOUND;
    }

    fclose(out);
    fclose(err);

    if (exit_code == BZR_ERRSTREAM_FOUND) {
      BString out_str = output_str;
      delete[] output_str;
      out_str << "\n" << err_stream_content << "\n";
      output_str = new char[strlen(out_str.String()) + 1];
      strcpy(output_str, out_str.String());
    }
  }

  // Send signal to quit thread only AFTER pipes are closed
  if (exit_code == BZR_CANCEL_ARCHIVER) {
    terminate_thread(tid);
  }

  return exit_code;
}

status_t RarArchiver::read_test(FILE* fp, char*& output_str,
                                BMessenger* progress, volatile bool* cancel) {
  // Simply read the entire output of the test process and dump it to the error
  // window (though it need not be an error, it will simply report the output of
  // arj -t
  status_t exit_code = BZR_DONE;
  char line_string[999];
  int32 line_count = -1;
  BString full_output_str;

  while (fgets(line_string, 998, fp)) {
    if (cancel && *cancel == true) {
      exit_code = BZR_CANCEL_ARCHIVER;
      break;
    }

    strip_newline(line_string);
    full_output_str << line_string << "\n";
    line_count++;

    // Skip first 4 line which contains Archive: <path of archive> | We don't
    // need this here
    if (line_count > 3) {
      char* testing_str = line_string;
      testing_str += count_chars_in_front(testing_str, ' ');

      if (strncmp(testing_str, "Testing     ", 12) == 0) {
        // The format of testingStr is now "Testing   path-here    OK"
        // Number of spaces between path and OK is not constant
        BString path_str = testing_str;
        if (path_str.FindLast("OK") < 0) {
          exit_code = BZR_ERRSTREAM_FOUND;
        }

        path_str.RemoveLast("OK");
        while (path_str.Length() > 0 &&
               path_str[path_str.Length() - 1] ==
                   ' ') {  // Trim right hand side spaces
          path_str.RemoveLast(" ");
        }

        if (path_str.ByteAt(path_str.Length() - 1) != '/') {
          send_progress(progress, final_path_component(
                                      text_after(path_str.String(), 12)));
        }
      }
    }
  }

  output_str = new char[full_output_str.Length() + 1];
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
                          BMessage* /*message*/, BMessage* /*addedPaths*/,
                          BMessenger* /*progress*/, volatile bool* /*cancel*/) {
  return BZR_NOT_SUPPORTED;
}

status_t RarArchiver::delete_files(char*& /*outputStr*/, BMessage* /*message*/,
                                   BMessenger* /*progress*/,
                                   volatile bool* /*cancel*/) {
  return BZR_NOT_SUPPORTED;
}

status_t RarArchiver::create(BPath* /*archivePath*/, const char* /*relPath*/,
                             BMessage* /*fileList*/, BMessage* /*addedPaths*/,
                             BMessenger* /*progress*/,
                             volatile bool* /*cancel*/) {
  return BZR_NOT_SUPPORTED;
}

void RarArchiver::build_default_menu() {
  std::unique_ptr<BMenuItem> item;

  set_settings_menu(std::make_unique<BMenu>(type_str_));

  // Build the "While Extracting" sub-menu
  auto extract_menu = std::make_unique<BMenu>(extracting_label);
  extract_menu->SetRadioMode(true);

  item = std::make_unique<BMenuItem>(always_overwrite_label, nullptr);
  item->SetMarked(true);
  extract_menu->AddItem(std::move(item));

  item = std::make_unique<BMenuItem>(no_overwrite_label, nullptr);
  item->SetMarked(false);
  extract_menu->AddItem(std::move(item));

  item = std::make_unique<BMenuItem>(update_label, nullptr);
  item->SetMarked(false);
  extract_menu->AddItem(std::move(item));

  item = std::make_unique<BMenuItem>(freshen_label, nullptr);
  item->SetMarked(false);
  extract_menu->AddItem(std::move(item));

  // Build the "Other Options" sub-menu
  auto others_menu = std::make_unique<BMenu>(other_options_label);
  others_menu->SetRadioMode(false);

  item = std::make_unique<BMenuItem>(
      process_attributes_label,
      std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
  item->SetMarked(true);
  others_menu->AddItem(std::move(item));

  item = std::make_unique<BMenuItem>(
      keep_broken_label, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
  item->SetMarked(false);
  others_menu->AddItem(std::move(item));

  // Add sub-menus to settings menu
  settings_menu_->AddItem(std::move(extract_menu));
  settings_menu_->AddItem(std::move(others_menu));
}

void RarArchiver::set_mime_type() {
  // It seems the lha binary resets the mime-type of archives to
  // "application/octet-stream", after operations such as delete, add, create -
  // this function sets it back to the correct type
  BNode node(archive_path_.Path());
  if (node.InitCheck() == B_OK) {
    BNodeInfo node_info(&node);
    node_info.SetType((const char*)mime_list_.ItemAtFast(0L));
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
