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

#include <libbeezer/archivers/gzip_archiver.hpp>

#include <libbeezer/archive_entry.hpp>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers/factories.hpp>
#include <libbeezer/archivers/gzip_strings.hpp>
#include <libbeezer/archivers/scan_fields.hpp>
#include <libbeezer/archivers/tar_archiver.hpp>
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
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <stdio.h>   // NOLINT(modernize-deprecated-headers): POSIX's fdopen()
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <unistd.h>

namespace beezer::details {

namespace {

// The program of the format, searched in PATH
constexpr const char* gzip_program = "gzip";

}  // namespace

GZipArchiver::GZipArchiver() : TarArchiver(true) {
  // The list of supported mimetypes by this add-on, note the first (index 0)
  // mime-type in the list will be the one that will be used while creating
  // files using this add-on
  mime_list_.AddItem(strdup("application/x-gzip"));
  mime_list_.AddItem(strdup("application/x-gunzip"));
  mime_list_.AddItem(strdup("application/gzip"));
  mime_list_.AddItem(strdup("application/gunzip"));
  set_archive_type("gzip");
  set_archive_extension(".tar.gz");

  error_ = bzr_done;
  if (!is_binary_found(gzip_path_.data(), gzip_program)) {
    error_ = bzr_binary_missing;
    return;
  }
}

status_t GZipArchiver::read_open(FILE* fp) {
  const uint16 len = B_PATH_NAME_LENGTH + 500;
  std::array<char, len> line_string{};
  std::array<char, len> size_str{};
  std::array<char, len> method_str{};
  std::array<char, len> packed_str{};
  std::array<char, len> ratio_str{};
  std::array<char, len> day_str{};
  std::array<char, len> month_str{};
  std::array<char, len> hour_str{};
  std::array<char, len> minute_str{};
  std::array<char, 80> date_str{};
  std::array<char, len> crc_str{};
  std::array<char, len> path_str{};
  // NewGUI port: every field as long as a line, so that no field of a line
  // overruns its buffer (Haiku's fixed sizes were overrun by a long name or
  // size), and empty when scan_fields() does not reach it

  // Skip first header line
  if (fgets(line_string.data(), len, fp) == nullptr) {
    return bzr_done;
  }

  while (fgets(line_string.data(), len, fp) != nullptr) {
    strip_newline(line_string.data());

    clear_fields({size_str.data(), method_str.data(), packed_str.data(),
                  ratio_str.data(), day_str.data(), month_str.data(),
                  hour_str.data(), minute_str.data(), crc_str.data(),
                  path_str.data()});
    scan_fields(
        line_string.data(),
        "%[^ ] %[^ ] %[^ ] %[^ ] %[0-9]:%[0-9] %[0-9] %[0-9] %[^ ]%[^\n]",
        {method_str, crc_str, month_str, day_str, hour_str, minute_str,
         packed_str, size_str, ratio_str, path_str});

    BString path_string = path_str.data();
    path_string.Remove(0, 1);

    // Ugly cruft -- gzip does NOT report the file time of the compressed file
    // correctly - no year hard-to-read output format etc, so we take the last
    // modified time of the archive as the modified time of the file inside it -
    // this should be accurate
    time_t mod_time = 0;
    tm mod_tm{};
    const BEntry archive_entry(archive_path_.Path(), true);
    archive_entry.GetModificationTime(&mod_time);
    localtime_r(&mod_time, &mod_tm);
    format_date(date_str.data(), 60, &mod_tm);

    // Check to see if last char of pathStr = '/' add it as folder, else as a
    // file
    const int32 path_length = path_string.Length() - 1;
    if (path_length >= 0 && path_string[path_length] == '/') {
      entries_list_.AddItem(new ArchiveEntry(
          true, path_string.String(), size_str.data(), packed_str.data(),
          date_str.data(), mod_time, method_str.data(), crc_str.data()));
    } else {
      entries_list_.AddItem(new ArchiveEntry(
          false, path_string.String(), size_str.data(), packed_str.data(),
          date_str.data(), mod_time, method_str.data(), crc_str.data()));
    }
  }

  return bzr_done;
}

status_t GZipArchiver::open(entry_ref* ref, Message* file_list) {
  archive_ref_ = *ref;
  archive_path_.SetTo(ref);

  const BString dest_path = init_tar_file_path(ref->name);
  // NewGUI port: the program's output goes into the file directly; Haiku's
  // version ran
  // "/bin/sh -c" with the paths in quotes, which a quote or $(...) in a name
  // turned into other commands
  pipe_mgr_.flush_args();
  pipe_mgr_ << gzip_path_.data() << "-c" << "-d" << archive_path_.Path();
  pipe_mgr_.set_output_file(tar_file_path_.data());
  pipe_mgr_.pipe();

  // Now check if its a pure GZip file or a .tar.gz
  // NewGUI port: Haiku's version let update_mime_info() sniff the type; on
  // Linux the archiver looks for tar's magic itself
  std::array<char, B_MIME_TYPE_LENGTH> mime_buf{};
  strcpy(mime_buf.data(), TarArchiver::is_tar_file(dest_path.String())
                              ? "application/x-tar"
                              : "");

  // 0.08 -- Check if extension is ".tar"
  bool is_tar_extension = false;
  const BString extension_str = dest_path.String();
  const int32 found = extension_str.IFindLast(".tar");
  if (found == extension_str.Length() - 4) {
    is_tar_extension = true;
  }

  tar_ark_ = false;
  if (strcmp(mime_buf.data(), "application/tar") == 0 ||
      strcmp(mime_buf.data(), "application/x-tar") == 0 || is_tar_extension) {
    tar_ark_ = true;
    const BEntry dest_entry(dest_path.String(), false);
    entry_ref dest_ref;
    dest_entry.GetRef(&dest_ref);
    const status_t exit_code = TarArchiver::open(&dest_ref, file_list);

    // Reset these as TarArchiver's open() would have changed them
    archive_path_.SetTo(ref);
    strcpy(ark_file_path_.data(), archive_path_.Path());
    archive_ref_ = *ref;
    return exit_code;
  }
  // its a pure GZip
  pipe_mgr_.flush_args();
  pipe_mgr_ << gzip_path_.data() << "-lv" << archive_path_.Leaf();

  FILE* out = nullptr;
  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};

  BPath parent_path;
  archive_path_.GetParent(&parent_path);
  pipe_mgr_.set_working_directory(parent_path.Path());
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    return B_ERROR;  // Handle unloadable error here
  }

  resume_thread(tid);

  close(errdes[1]);
  close(outdes[1]);

  // As in Haiku's version, opening succeeds whatever the program said
  out = fdopen(outdes[0], "r");
  (void)read_open(out);

  fclose(out);

  err = fdopen(errdes[0], "r");
  (void)Archiver::read_err_stream(err, nullptr);
  fclose(err);

  return bzr_done;
}

status_t GZipArchiver::extract(entry_ref* ref_to_dir, Message* message,
                               Messenger* progress, volatile bool* cancel) {
  if (!tar_ark_) {
    const BPath dest_path(ref_to_dir);
    if (strcmp(dest_path.Path(), temp_directory_path()) == 0) {
      return bzr_done;  // as we already have unpacked it in temp, don't repeat
    }
    BString dest_file_path = dest_path.Path();
    dest_file_path << '/' << output_file_name(archive_path_.Leaf());

    // NewGUI port: the program's output goes into the file directly; Haiku's
    // version ran
    // "/bin/sh -c" with the paths in quotes, which a quote or $(...) in a
    // name turned into other commands
    pipe_mgr_.flush_args();
    pipe_mgr_ << gzip_path_.data() << "-c" << "-d" << archive_path_.Path();
    pipe_mgr_.set_output_file(dest_file_path.String());
    pipe_mgr_.pipe();

    if (progress != nullptr) {
      send_progress_message(progress);
    }

    return bzr_done;
  }
  archive_path_ = tar_file_path_.data();
  const status_t exit_code =
      TarArchiver::extract(ref_to_dir, message, progress, cancel);
  archive_path_ = ark_file_path_.data();
  return exit_code;
}

status_t GZipArchiver::test(char*& output_str, Messenger* progress,
                            volatile bool* /*cancel*/) {
  // Setup the archive testing process
  const BEntry archive_entry(archive_path_.Path(), true);
  if (!archive_entry.Exists()) {
    output_str = nullptr;
    return bzr_archive_path_init_error;
  }

  pipe_mgr_.flush_args();
  pipe_mgr_ << gzip_path_.data() << "-t" << archive_path_.Path();

  FILE* err = nullptr;
  std::array<int, 2> outdes{};
  std::array<int, 2> errdes{};
  const thread_id tid = pipe_mgr_.pipe(outdes.data(), errdes.data());

  if (tid == B_ERROR || tid == B_NO_MEMORY) {
    output_str = nullptr;  // Handle unzip unloadable error here
    return B_ERROR;
  }

  resume_thread(tid);

  BString error_string;
  close(outdes[1]);
  close(errdes[1]);
  err = fdopen(errdes[0], "r");
  Archiver::read_stream(err, error_string);
  close(outdes[0]);
  fclose(err);

  status_t exit_code = bzr_done;
  if (error_string.Length() > 0) {
    exit_code = bzr_errstream_found;
    output_str = new char[static_cast<size_t>(error_string.Length()) + 1];
    strcpy(output_str, error_string.String());
  }

  send_progress_message(progress);
  return exit_code;
}

status_t GZipArchiver::add(bool create_mode, const char* relative_path,
                           Message* message, Message* added_paths,
                           Messenger* progress, volatile bool* cancel) {
  if (tar_ark_) {
    archive_path_ = tar_file_path_.data();
    const status_t exit_code = TarArchiver::add(
        create_mode, relative_path, message, added_paths, progress, cancel);
    archive_path_ = ark_file_path_.data();

    compress_from_temp();
    return exit_code;
  }
  return bzr_not_supported;
}

status_t GZipArchiver::delete_files(char*& output_str, Message* message,
                                    Messenger* progress,
                                    volatile bool* cancel) {
  if (tar_ark_) {
    archive_path_ = tar_file_path_.data();
    const status_t exit_code =
        TarArchiver::delete_files(output_str, message, progress, cancel);
    archive_path_ = ark_file_path_.data();

    compress_from_temp();
    return exit_code;
  }
  return bzr_not_supported;
}

status_t GZipArchiver::create(BPath* archive_path, const char* rel_path,
                              Message* file_list, Message* added_paths,
                              Messenger* progress, volatile bool* cancel) {
  // true=>normalize path, which means everything otherthan the leaf must exist,
  // meaning we have everything ready and only need to create the leaf (by add)
  archive_path_.SetTo(archive_path->Path(), nullptr, true);

  // We only support creation of .tar.gz not pure .gz
  tar_ark_ = true;
  strcpy(ark_file_path_.data(), archive_path_.Path());
  init_tar_file_path(archive_path->Leaf());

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

bool GZipArchiver::needs_temp_directory() const { return true; }

void GZipArchiver::build_default_menu() {
  set_settings_menu(std::make_unique<widgets::Menu>(type_str_));

  // Build the compression-level sub-menu
  auto ratio_menu = std::make_unique<widgets::Menu>(compression_level_label);
  ratio_menu->set_radio_mode(true);

  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level1_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level2_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level3_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level4_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level5_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level6_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level7_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level8_label, nullptr));
  ratio_menu->add_item(
      std::make_unique<widgets::MenuItem>(level9_label, nullptr));

  ratio_menu->find_item(level6_label)->set_marked(true);

  // Add sub-menus to settings menu
  settings_menu_->add_item(std::move(ratio_menu));
}

BString GZipArchiver::output_file_name(const char* full_file_name) {
  // Given a full filename (with extension) this function removes
  // if the filename ends with one of the extensions in extns[], otherwise it
  // returns the full filename
  BString output_file_name = full_file_name;

  const int8 extns_count = 2;
  const auto extns = std::to_array<const char*>({".gz", ".Z"});

  int32 found = -1;
  for (int32 i = 0; i < extns_count && found <= 0; i++) {
    found = output_file_name.IFindLast(extns[static_cast<size_t>(i)]);
  }

  if (found > 0) {
    output_file_name.Truncate(found);
  }

  else if (const int32 tar_found = output_file_name.IFindLast(".tgz");
           tar_found > 0)  // special case
  {
    output_file_name.Truncate(tar_found);
    output_file_name += ".tar";
  }

  return output_file_name;
}

std::vector<int32> GZipArchiver::hidden_columns() const {
  if (tar_ark_) {
    return TarArchiver::hidden_columns();
  }
  return {};
}

void GZipArchiver::compress_from_temp() {
  // Get the compression ratio from the settings menu
  widgets::Menu* ratio_menu = settings_menu_->find_item(level1_label)->menu();
  const std::string level =
      std::format("-{}", 1 + ratio_menu->find_marked_index());

  // Re-compress file, from .tar in temp to gzip
  // NewGUI port: the program's output goes into the file directly; Haiku's
  // version ran
  // "/bin/sh -c" with the paths in quotes, which a quote or $(...) in a name
  // turned into other commands
  pipe_mgr_.flush_args();
  pipe_mgr_ << gzip_path_.data() << "-c" << level.c_str()
            << tar_file_path_.data();
  pipe_mgr_.set_output_file(archive_path_.Path());
  pipe_mgr_.pipe();
}

BString GZipArchiver::init_tar_file_path(const char* leaf) {
  BString dest_path = temp_directory_path();
  dest_path << "/" << output_file_name(leaf);
  strcpy(tar_file_path_.data(), dest_path.String());
  return dest_path;
}

void GZipArchiver::send_progress_message(Messenger* progress) {
  // the bar moves one step, without a text
  if (progress == nullptr) {
    return;
  }

  Message update_message(bzr_update_progress);
  Message reply('DUMB');
  (void)update_message.add_float("delta", 1.0F);
  (void)progress->send_message(update_message, &reply);
}

bool GZipArchiver::can_add_files() const {
  if (!tar_ark_) {
    return false;
  }
  return TarArchiver::can_add_files();
}

// NewGUI port: in place of the add-on's load_archiver() (see archivers.cpp)
Archiver* new_gzip_archiver() { return new GZipArchiver(); }

}  // namespace beezer::details
