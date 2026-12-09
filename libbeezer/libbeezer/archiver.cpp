/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2014, Chris Roberts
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

#include <libbeezer/archiver.hpp>

#include <libbeezer/app_utils.hpp>
#include <libbeezer/archive_entry.hpp>
#include <libbeezer/hash_table.hpp>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>

#include <Debug.h>
#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <File.h>
#include <List.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/Bitmap.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <array>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup(), strnlen()
#include <strings.h>
#include <unistd.h>

namespace beezer {

Archiver::Archiver() {
  settings_directory_path_ = nullptr;
  settings_menu_ = nullptr;
  cached_path_ = nullptr;
  hash_table_ = nullptr;
  temp_dir_path_ = nullptr;
  folding_level_ = 3;
  password_required_ = false;

  type_str_ = strdup("");
  extension_str_ = strdup("");
}

Archiver::~Archiver() {
  // No need to delete m_settingsMenu as our MainWindow will do it automatically
  // i.e. it never removes it from its Settings Menu so it will be deleted
  // automatically If the window relinquishes the menu from the Settings menu
  // then we will need to delete it, but this is not the case as
  // one-window-one-addon ONLY is what main app follows

  free((char*)type_str_);
  free((char*)extension_str_);
  free((char*)settings_directory_path_);
  if (temp_dir_path_ != nullptr) {
    free((char*)temp_dir_path_);
  }

  int32 const entry_count = entries_list_.CountItems();
  for (int32 i = 0; i < entry_count; i++) {
    delete reinterpret_cast<ArchiveEntry*>(entries_list_.ItemAtFast(i));
  }

  delete hash_table_;

  int32 const mime_count = mime_list_.CountItems();
  for (int32 i = 0; i < mime_count; i++) {
    free(reinterpret_cast<char*>(mime_list_.ItemAtFast(i)));
  }

  reset_cache();
}

inline void Archiver::reset_cache() {
  if (cached_path_ != nullptr) {
    free((char*)cached_path_);
    cached_path_ = nullptr;
  }
}

status_t Archiver::init_check() const { return error_; }

void Archiver::set_folding_level(int8 level) { folding_level_ = level; }

void Archiver::set_temp_directory_path(const char* path) {
  temp_dir_path_ = strdup(path);
}

const char* Archiver::temp_directory_path() const { return temp_dir_path_; }

void Archiver::set_archive_type(const char* type) {
  free((char*)type_str_);
  type_str_ = strdup(type);
}

const char* Archiver::archive_type() const { return type_str_; }

void Archiver::set_archive_extension(const char* extension) {
  free((char*)extension_str_);
  extension_str_ = strdup(extension);
}

const char* Archiver::archive_extension() const { return extension_str_; }

HashTable* Archiver::table() const { return hash_table_; }

BList* Archiver::mime_type_list() const {
  return const_cast<BList*>(&mime_list_);
}

BMessage* Archiver::error_message() const {
  return const_cast<BMessage*>(&error_details_);
}

void Archiver::set_icon_list(
    const std::vector<std::shared_ptr<const BBitmap>>& list) {
  // Store named pointer variables - for convenience and quick reference
  auto icon = [&list](size_t index) {
    return index < list.size() ? list[index] : nullptr;
  };
  folder_bmp_ = icon(0);
  binary_bmp_ = icon(1);
  html_bmp_ = icon(2);
  text_bmp_ = icon(3);
  source_bmp_ = icon(4);
  audio_bmp_ = icon(5);
  archive_bmp_ = icon(6);
  package_bmp_ = icon(7);
  pdf_bmp_ = icon(8);
  image_bmp_ = icon(9);
}

void Archiver::get_lists(BList*& file_list, BList*& folder_list) const {
  file_list = (BList*)&file_list_;
  folder_list = (BList*)&folder_list_;
}

void Archiver::terminate_thread(thread_id tid) {
  thread_info t_info;
  if (get_thread_info(tid, &t_info) ==
      B_OK) {  // Verify if thread is still running then terminate
    send_signal((pid_t)tid, SIGTERM);
  }
}

void Archiver::wait_reading_away(thread_id tid, int* outdes) {
  // NewGUI port: waits for the program while another thread reads its output
  // away. Haiku's archivers waited first and read (or closed) the pipe
  // afterwards, so a program writing more than the pipe holds (unzip's line per
  // file, from about a thousand files on) waited for a reader that waited for
  // it. The write end is closed here (and set to -1, so that the caller's
  // close() does nothing), for the reader to see the end of the output when the
  // program ends.
  close(outdes[1]);
  outdes[1] = -1;

  const int read_end = outdes[0];
  std::thread reader([read_end]() {
    std::array<char, 4096> buffer{};
    while (read(read_end, buffer.data(), sizeof(buffer)) > 0) {
      ;
    }
  });

  status_t exit_code;
  wait_for_thread(tid, &exit_code);
  reader.join();
}

void Archiver::fill_lists(BList* files, BList* dirs) {
  // Reset cache before filling our lists - bug fixed
  reset_cache();

  const int32 entry_count = entries_list_.CountItems();
  prepare_hash_table(entry_count);

  BList file_list;
  BList dir_list;
  for (int32 i = 0; i < entry_count; i++) {
    auto* entry = reinterpret_cast<ArchiveEntry*>(entries_list_.ItemAtFast(i));
    if (entry->dir_str != nullptr) {
      add_dir_path_to_table(&dir_list, entry->dir_str);
    }

    // Don't call with folder items to filepath table function
    if (!entry->is_dir) {
      add_file_entry(&file_list, entry);
    }

    delete entry;
  }

  entries_list_.MakeEmpty();
  add_folder_entries(&dir_list);

  if (files != nullptr) {
    files->AddList(&file_list);
  }
  if (dirs != nullptr) {
    dirs->AddList(&dir_list);
  }

  file_list_.AddList(&file_list);
  folder_list_.AddList(&dir_list);
}

void Archiver::prepare_hash_table(int32 entry_count) {
  // Dynamically size hash table for improved performance
  if (hash_table_ == nullptr) {
    hash_table_ = new HashTable(
        HashTable::optimal_size(static_cast<int32>(entry_count * 3.5L)));
    if (hash_table_ == nullptr) {
      debugger("couldn't alloc hash table");
    }
  }

  // First time opening, CountItems() will be zero, thereby we won't delete and
  // reallocate hash table
  if (!can_partially_open() && hash_table_->count_items() > 0) {
    hash_table_->delete_table();
    hash_table_ = new HashTable(
        HashTable::optimal_size(static_cast<int32>(entry_count * 3.5L)));
    file_list_.MakeEmpty();
    folder_list_.MakeEmpty();
  }
}

void Archiver::add_file_entry(BList* file_list, ArchiveEntry* entry) {
  HashEntry* item = add_file_path_to_table(file_list, entry->path_str);

  // Get rid of trailing slash
  if (entry->dir_str != nullptr) {
    entry->dir_str[strlen(entry->dir_str) - 1] = '\0';
  }

  // Check for folders without any files, in which case ArchiveEntry will
  // exist but will have its fileName as "" (not NULL but "")
  ListEntry* list_item;
  list_item = new ListEntry(
      0UL, false, false, bitmap_for_extension(entry->name_str), entry->name_str,
      entry->ratio_str, entry->dir_str, entry->method_str, entry->crc_str,
      entry->path_str, atoll(entry->size_str), atoll(entry->packed_str),
      entry->time_value);

  // If file doesn't exist simply set its HashItem to have its listentry
  if (item != nullptr) {
    item->clv_item = list_item;
  } else {
    // Or else update old listentry with new one
    // NewGUI port: an empty path was never added, so there may be no entry
    // to update
    HashEntry* existing_item = hash_table_->find(entry->path_str);
    ListEntry* existing_entry =
        existing_item != nullptr ? existing_item->clv_item : nullptr;
    if ((existing_entry != nullptr) && !existing_entry->is_super_item()) {
      existing_item->clv_item->update(list_item);
    }

    // Now if existingEntry is NULL that means there exists a folder and
    // file with the same name in the archive, we don't handle such an odd
    // situation

    delete list_item;
  }
}

void Archiver::add_folder_entries(BList* dir_list) {
  // Create folder items also add to hash table for quick finding & uniqueness
  for (int32 i = 0; i < dir_list->CountItems(); i++) {
    auto* item = reinterpret_cast<HashEntry*>(dir_list->ItemAtFast(i));
    const char* dir_path = item->path_str;

    if (item->clv_item != nullptr) {
      continue;
    }

    const auto level = static_cast<uint32>(last_occurrence(dir_path, '/'));
    const bool expand = is_folded_open(level);

    // Get parent's path without the slash (true = truncate slash)
    char* parent_dir_path = parent_path(dir_path, true);
    auto* item_entry = new ListEntry(
        level, true, expand, folder_bmp_, leaf_from_path(dir_path), nullptr,
        parent_dir_path, nullptr, nullptr, dir_path, 0, 0, 0);
    item->clv_item = item_entry;
    free(parent_dir_path);
  }
}

bool Archiver::is_folded_open(uint32 level) const {
  // Try to determine whether to show the dir item expanded or not as quick as
  // possible
  if (folding_level_ == 3) {
    return true;
  }
  return (folding_level_ == 1 || folding_level_ == 2) &&
         (int8)level < folding_level_;
}

inline int Archiver::compare_hash_entries(const void* a, const void* b) {
  auto* x(reinterpret_cast<HashEntry*>(&a));
  auto* y(reinterpret_cast<HashEntry*>(&b));
  return strcasecmp(x->path_str, y->path_str);
}

void Archiver::add_dir_path_to_table(BList* dir_list, const char* path) {
  // Check with previous path (For consecutive files of same folder - quick
  // check and exit)
  if (cached_path_ != nullptr && strcmp(cached_path_, path) == 0) {
    return;
  }

  // Make sure "path" is unique
  if (hash_table_->is_found(path)) {
    return;
  }

  // Store the full-path of the dir in the cache, so that files in consecutive
  // directories get a significant speed boost as we won't enter the loop below
  // (the check at the beginning of this function will make sure of that)
  reset_cache();
  cached_path_ = strdup(path);

  // Break folders from the path, add each folder to the hash table.
  // e.g. bebook/art/deskbar/ will be added as 3 items: bebook, bebook/art,
  // bebook/art/deskbar
  auto len = static_cast<int32>(strlen(path));
  for (int32 i = 0; i < len; i++) {
    if (path[i] != '/') {
      continue;
    }

    char* t = new char[static_cast<size_t>(i) + 1];
    strncpy(t, path, static_cast<size_t>(i));
    t[i] = '\0';

    bool insert_failed;
    hash_table_->insert(t, &insert_failed, false);
    if (!insert_failed) {
      dir_list->AddItem((void*)(hash_table_->last_added_entry()));
    } else {
      delete[] t;  // NewGUI port: the table has the path already and did not
                   // take 't'
    }
    // For efficiency: we made Hashtable to use 't' rather than copy it, so
    // don't delete[] t here.
  }
}

HashEntry* Archiver::add_file_path_to_table(BList* file_list,
                                            const char* path) {
  // Try and insert the file's path into the hash table
  if (strlen(path) > 0) {
    if (can_replace_files()) {
      bool insert_failed;
      hash_table_->insert((char*)path, &insert_failed,
                          true);  // copy path into hashtable
      if (!insert_failed) {
        HashEntry* added_item = hash_table_->last_added_entry();
        file_list->AddItem((void*)added_item);

        return added_item;
      }
    } else {
      HashEntry* added_item = hash_table_->force_insert((char*)path, true);
      file_list->AddItem((void*)added_item);
      return added_item;
    }
  }

  return nullptr;
}

std::shared_ptr<const BBitmap> Archiver::bitmap_for_extension(
    const char* str) const {
  // It seems this is fine, implementing a hashmap or similar structure won't
  // give a significant speed boost according to NathanW of BeShare
  const std::optional<std::string> extn = extension(str, 4);
  std::shared_ptr<const BBitmap> icon = binary_bmp_;
  if (extn) {
    if (*extn == "htm" || *extn == "html") {
      icon = html_bmp_;
    } else if (*extn == "cpp" || *extn == "c" || *extn == "h" ||
               *extn == "py" || *extn == "rb") {
      icon = source_bmp_;
    } else if (*extn == "txt" || *extn == "sh" || *extn == "doc") {
      icon = text_bmp_;
    } else if (*extn == "bmp" || *extn == "gif" || *extn == "png" ||
               *extn == "jpg" || *extn == "jpeg" || *extn == "tga" ||
               *extn == "tiff") {
      icon = image_bmp_;
    } else if (*extn == "z" || *extn == "zip" || *extn == "gz" ||
               *extn == "gzip" || *extn == "tgz" || *extn == "xz" ||
               *extn == "txz") {
      icon = archive_bmp_;
    } else if (*extn == "wav" || *extn == "mp3" || *extn == "mp2" ||
               *extn == "aiff" || *extn == "riff" || *extn == "ogg" ||
               *extn == "mod" || *extn == "mid" || *extn == "midi") {
      icon = audio_bmp_;
    } else if (*extn == "pdf") {
      icon = pdf_bmp_;
    } else if (*extn == "pkg") {
      icon = package_bmp_;
    }
  }

  return icon;
}

status_t Archiver::read_err_stream(FILE* fp, const char* escape_seq) {
  // Read entire stream into a BString, check for errors
  BString full_error_string;
  read_stream(fp, full_error_string);

  if ((full_error_string.Length() > 0L)) {
    // An option string to escape ("Empty archive warning" lines etc. can be
    // passed here) and in general any line which must not be treated as an
    // error
    if ((escape_seq != nullptr) &&
        full_error_string.FindFirst(escape_seq) >= 0L) {
      return BZR_DONE;
    }

    (void)error_details_.RemoveName(error_string_field);
    (void)error_details_.AddString(error_string_field,
                                   full_error_string.String());
    return BZR_ERRSTREAM_FOUND;
  }

  return BZR_DONE;
}

void Archiver::read_stream(FILE* fp, BString& str) const {
  // Read entire stream into a BString (NewGUI port: up to EOF; Haiku's version
  // took a byte 255 for the end and dropped it)
  int c;
  while ((c = fgetc(fp)) != EOF) {
    str << (char)c;
  }
}

void Archiver::clear_fields(std::initializer_list<char*> fields) {
  for (char* field : fields) {
    field[0] = '\0';
  }
}

const char* Archiver::text_after(const char* text, size_t offset) {
  return strnlen(text, offset) == offset ? text + offset : "";
}

void Archiver::strip_newline(char* line) {
  size_t const length = strlen(line);
  if (length > 0 && line[length - 1] == '\n') {
    line[length - 1] = '\0';
  }
}

BList Archiver::hidden_columns(BList* /*columns*/) const {
  // By default return all columns as available (ie empty hidden list) columns
  // for the archiver Derived classes will over-ride removing unwanted column
  // indices Indices are: 0-name 1-size 2-packed 3-ratio 4-path 5-date 6-method
  // 7-crc
  BList const ret_list;
  return ret_list;
}

bool Archiver::supports_comment() const {
  // By default we don't support comments - Derived classes will override as
  // necessary Zip, for instance, will override this function and return true -
  // others like gzip won't
  return false;
}

bool Archiver::can_delete_files() const {
  // Archivers (Rar at the moment) can't delete files accurately, hence will
  // override this and return false
  return true;
}

bool Archiver::can_add_empty_folders() const {
  // Arj for example, can't add empty folders, hence will override this and
  // return false
  return true;
}

bool Archiver::can_create_archives() const { return true; }

bool Archiver::can_add_files() const {
  // Gzip, bzip2 for example, can't add files, hence they will override this and
  // return false
  return true;
}

bool Archiver::can_replace_files() const {
  // Tar, for example, can't replace existing files while adding new ones with
  // the same name, in which case it will override this and return false
  return true;
}

bool Archiver::can_partially_open() const {
  // Tar, for example, needs to reload every time a file is added (appended)
  // which will override this and return false
  return true;
}

bool Archiver::needs_temp_directory() const {
  // For archivers like tar.gzip it will set this to true, so that the main app
  // will create and pass the path of the temporary directory which is needed by
  // gzip as it works on a temp dir unlike zip
  return false;
}

bool Archiver::supports_folder_entity() const {
  // An ugly thing we need to do for zip-because zip binary will not delete all
  // files under a folder given the folder name, but things like tar will - and
  // tar will not work fully when folder/* is given (eg: files like .doomrc
  // won't be deleted by tar when /* is given) so for things like tar this will
  // be true, zip will override this function and return false so that zip will
  // be given dir/* to delete a dir while tar will be given dir/ to delete the
  // folder, zip don't support folder entities
  return true;
}

void Archiver::set_password(const char* password) { password_ = password; }

BString Archiver::password() const { return password_; }

bool Archiver::supports_password() const { return false; }

bool Archiver::password_required() const {
  // "m_passwordRequired" will be true/false depending on the derived class'
  // open() function
  // -- rar for example, can find out while "listing" an archive contents
  // whether it requires password or not in which case it will set
  // m_passwordRequired to true
  return password_required_;
}

status_t Archiver::get_comment(char*& comment_str) {
  comment_str = nullptr;
  return BZR_DONE;
}

status_t Archiver::set_comment(char* /*commentStr*/,
                               const char* /*tempDirPath*/) {
  return BZR_DONE;
}

bool Archiver::is_binary_found(char* file_path, const char* file_name) {
  // NewGUI port: the directories of $PATH (Haiku's version asked BPathFinder
  // for the bin directories)
  const char* search_path = getenv("PATH");
  BString const paths =
      search_path != nullptr ? search_path : "/usr/local/bin:/usr/bin:/bin";
  int32 start = 0;
  while (start <= paths.Length()) {
    int32 end = paths.FindFirst(':', start);
    if (end < 0) {
      end = paths.Length();
    }

    BString directory;
    paths.CopyInto(directory, start, end - start);
    start = end + 1;
    if (directory.Length() == 0) {
      continue;
    }

    BPath const path(directory.String(), file_name);
    if (path.InitCheck() == B_OK && access(path.Path(), X_OK) == 0) {
      BEntry const entry(path.Path());
      if (entry.Exists() && !entry.IsDirectory()) {
        strcpy(file_path, path.Path());
        return true;
      }
    }
  }

  file_path[0] = '\0';
  return false;
}

void Archiver::set_settings_directory_path(const char* path) {
  if (settings_directory_path_ != nullptr) {
    free((char*)settings_directory_path_);
  }

  settings_directory_path_ = strdup(path);
}

BMenu* Archiver::settings_menu() const { return settings_menu_; }

void Archiver::set_settings_menu(std::unique_ptr<BMenu> menu) {
  owned_settings_menu_ = std::move(menu);
  settings_menu_ = owned_settings_menu_.get();
}

std::unique_ptr<BMenu> Archiver::release_settings_menu() {
  return std::move(owned_settings_menu_);
}

void Archiver::build_default_menu() {
  // Empty implementation (i.e. m_settingsMenu will be NULL if control comes
  // here)
}

namespace {

// NewGUI port: Haiku's version archived the menu (BMenu::Archive()), which
// NewGUI has not; the settings are which items are marked, so this saves them
// by their labels and load_settings_menu() marks them in the default menu. A
// label the menu no longer has is left out, a new one keeps its default.
void marked_items_of(BMenu* menu, BMessage& settings) {
  // Depth first, in the order of the menu; the stack holds the menus being
  // walked and the index of their next item
  std::vector<std::pair<BMenu*, int32>> stack{{menu, 0}};
  while (!stack.empty()) {
    auto& [current, next] = stack.back();
    if (next >= current->CountItems()) {
      stack.pop_back();
      continue;
    }
    BMenuItem* item = current->ItemAt(next++);
    if (BMenu* submenu = item->Submenu()) {
      stack.emplace_back(submenu, 0);
    } else if (!item->Label().empty()) {
      (void)settings.AddBool(item->Label(), item->IsMarked());
    }
  }
}

BString settings_file_path(const char* directory, const char* type) {
  BString temp = type;
  temp.ToLower();  // Use lowercase filenames :)

  BString settings_file_path = directory;
  settings_file_path << "/" << temp.String() << "_settings";
  return settings_file_path;
}

}  // namespace

void Archiver::save_settings_menu() {
  if (settings_menu_ == nullptr) {
    return;
  }

  // Make sure our settings folder exists!
  // Now when the app launches if there is NO folder our m_settingsDirectoryPath
  // would be NULL in which case don't bother creating/saving
  if (settings_directory_path_ == nullptr) {
    return;
  }

  BDirectory const settings_directory(settings_directory_path_);
  if (settings_directory.InitCheck() != B_OK) {
    return;
  }

  BMessage settings_msg;
  marked_items_of(settings_menu_, settings_msg);
  auto flattened = settings_msg.Flatten();
  if (!flattened) {
    return;
  }

  // Setup the file for writing the settings onto
  BFile settings_file(
      settings_file_path(settings_directory_path_, type_str_).String(),
      B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);
  settings_file.Write(flattened->data(), flattened->size());
}

void Archiver::load_settings_menu() {
  build_default_menu();
  if ((settings_menu_ == nullptr) || settings_directory_path_ == nullptr) {
    return;
  }

  // Load settings file of archiver
  BFile settings_file;
  if (settings_file.SetTo(
          settings_file_path(settings_directory_path_, type_str_).String(),
          B_READ_ONLY) != B_OK) {
    return;
  }

  off_t size = 0;
  if (settings_file.GetSize(&size) != B_OK || size <= 0 ||
      size > 1024L * 1024L) {
    return;
  }
  std::vector<std::byte> data((size_t)size);
  if (std::cmp_not_equal(settings_file.Read(data.data(), data.size()),
                         data.size())) {
    return;
  }

  auto settings_msg = BMessage::FromFlattened(data);
  if (!settings_msg) {
    return;
  }

  set_settings_state(*settings_msg);
}

void Archiver::get_settings_state(BMessage& state) const {
  if (settings_menu_ != nullptr) {
    marked_items_of(settings_menu_, state);
  }
}

void Archiver::set_settings_state(const BMessage& state) {
  for (const BFieldInfo& info : state.Fields(BTypeCode::Bool)) {
    mark_settings_item(info.name.c_str(), state.GetBool(info.name, false));
  }
}

void Archiver::mark_settings_item(const char* label, bool marked) {
  BMenuItem* item =
      settings_menu_ != nullptr ? settings_menu_->FindItem(label) : nullptr;
  if (item == nullptr || item->Submenu() != nullptr) {
    return;
  }

  // In a radio menu only marking counts: marking one unmarks the others
  if (marked || item->Menu() == nullptr || !item->Menu()->IsRadioMode()) {
    item->SetMarked(marked);
  }
}

bool Archiver::is_marked(const char* label) const {
  BMenuItem* item =
      settings_menu_ != nullptr ? settings_menu_->FindItem(label) : nullptr;
  return item != nullptr && item->IsMarked();
}

void Archiver::send_progress(BMessenger* progress, const char* text,
                             const char* error) {
  // Haiku's archivers sent BZR_UPDATE_PROGRESS with a delta of one, the text
  // and an error if there was one, and waited for the reply
  if (progress == nullptr) {
    return;
  }

  BMessage update_message(BZR_UPDATE_PROGRESS);
  BMessage reply('DUMB');
  (void)update_message.AddFloat("delta", 1.0F);
  if (text != nullptr) {
    (void)update_message.AddString("text", text);
  }
  if (error != nullptr) {
    (void)update_message.AddString("error", error);
  }
  (void)progress->SendMessage(update_message, &reply);
}

int32 Archiver::count_paths(BMessage* message) {
  // The number of paths (strings) in the field kPath, 0 without the field, -1
  // if it holds something else (Haiku's archivers asked GetInfo() and returned
  // BZR_UNKNOWN for that)
  if (message == nullptr) {
    return 0;
  }

  auto info = message->GetInfo(path_field);
  if (!info) {
    return 0;
  }
  if (info->type != BTypeCode::String) {
    return -1;
  }
  return info->count;
}

const char* Archiver::path_at(BMessage* message, int32 index) {
  // The strings of a message are std::strings, so the view's data ends with a
  // null
  auto path = message->FindString(path_field, index);
  return path ? path->data() : nullptr;
}

status_t Archiver::check_extract(entry_ref* ref_to_dir, BMessage* message,
                                 bool check_dir, int32* count) const {
  if (check_dir) {
    BEntry const dir_entry(ref_to_dir);
    if (!dir_entry.Exists() || !dir_entry.IsDirectory()) {
      return BZR_EXTRACT_DIR_INIT_ERROR;
    }
  }

  BEntry const archive_entry(&archive_ref_, true);
  if (!archive_entry.Exists()) {
    return BZR_ARCHIVE_PATH_INIT_ERROR;
  }

  *count = count_paths(message);
  return *count < 0 ? BZR_UNKNOWN : BZR_DONE;
}

void Archiver::trim_trailing_spaces(BString& str) {
  while (str.Length() > 0 && str[str.Length() - 1] == ' ') {
    str.RemoveLast(" ");
  }
}

void Archiver::make_time(struct tm* time_struct, time_t* time_value,
                         const char* day, const char* month, const char* year,
                         const char* hour, const char* min, const char* sec) {
  // Zero-initialize time structure
  memset((void*)time_struct, 0, sizeof(*time_struct));

  int num_year = atoi(year);
  int const num_month = atoi(month) - 1;
  if (num_year >
      999) {  // Convert long year to short (as tm requires short year)
    num_year = num_year % 100;
  }

  if (num_year < 70) {
    num_year += 100;
  }

  // Set the fields we have
  time_struct->tm_sec = atoi(sec);
  time_struct->tm_min = atoi(min);
  time_struct->tm_hour = atoi(hour);
  time_struct->tm_mon = num_month;
  time_struct->tm_year = num_year;
  time_struct->tm_mday = atoi(day);

  // NewGUI port: the listings show local time, with or without daylight saving
  // time as it was then; mktime() knows which (Haiku's version took standard
  // time, an hour off in summer)
  time_struct->tm_isdst = -1;
  *time_value = mktime(time_struct);
}

void Archiver::format_date(char* date_str, size_t buf_size,
                           struct tm* time_struct) {
  strftime(date_str, buf_size, "%d/%m/%Y, %I:%M %p", time_struct);
}

}  // namespace beezer
