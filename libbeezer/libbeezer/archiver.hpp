/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#pragma once

#include <libbeezer/export.hpp>
#include <libbeezer/newgui.hpp>
#include <libbeezer/pipe_mgr.hpp>
#include <libbeezer/shared.hpp>

#include <Entry.h>
#include <List.h>
#include <Path.h>
#include <String.h>
#include <libngui/message.hpp>

#include <initializer_list>
#include <memory>
#include <vector>

#include <stdio.h>
#include <time.h>

namespace beezer {

class ArchiveEntry;
class HashTable;
class HashEntry;

// NewGUI port: the archivers are linked into Beezer (see Archivers.h) instead
// of being add-ons with load_archiver(); messages, menus and bitmaps are
// NewGUI's.

/*!
        \brief The base class of the archivers: one archive format, through the
        system's programs for it.

        An archiver runs the archive programs (zip, tar, 7za …) with PipeMgr and
        reads their output: Open() lists the archive into ArchiveEntry objects,
        FillLists() makes the rows of the archive's list from them, and Test(),
        extract(), add(), delete_files() and create() do what the window asks.
   Archivers are made by ArchiverForType() and ArchiverForMime()
   (archivers.hpp); the constructor of a derived class sets InitCheck() to
   bzr_binary_missing if the programs are not installed.

        The operations return bzr_done, or another code of shared.hpp
        (bzr_cancel_archiver, bzr_errstream_found with ErrorMessage() …), or
        B_ERROR if the program could not be started. Those that take a
        Messenger report each file to it (bzr_update_progress) and stop when
        \a cancel becomes true; without a messenger they run quietly.
*/
class LIBBEEZER_EXPORT Archiver {
 public:
  Archiver();
  virtual ~Archiver();
  Archiver(const Archiver&) = delete;
  Archiver& operator=(const Archiver&) = delete;
  Archiver(Archiver&&) = delete;
  Archiver& operator=(Archiver&&) = delete;

  //! The directory the settings of the archivers are saved in
  //! (save_settings_menu()).
  void set_settings_directory_path(const char* path);
  //! The icons of the rows, in the order of the main app's icon list: folder,
  //! binary, html, text, source, audio, archive, package, pdf, image. A missing
  //! one is NULL.
  void set_icon_list(
      const std::vector<std::shared_ptr<const gfx::Bitmap>>& list);
  //! Which folders fill_lists() opens: 0 none, 1 the top level, 2 two levels, 3
  //! all.
  void set_folding_level(int8 level);

  //! bzr_done if the archiver can work, bzr_binary_missing if a program it
  //! needs is not installed, bzr_optional_binary_missing if one it can do
  //! without is missing.
  [[nodiscard]] status_t init_check() const;
  //! The paths of the archive, made by fill_lists(); NULL before.
  [[nodiscard]] HashTable* table() const;
  //! The MIME types of the format (strings).
  [[nodiscard]] const BList* mime_type_list() const;
  //! The details of the last error: the program's error output in the field
  //! kErrorString.
  [[nodiscard]] const Message* error_message() const;
  //! Sets the name of the format ("zip").
  void set_archive_type(const char* type);
  //! The name of the format ("zip").
  [[nodiscard]] const char* archive_type() const;
  //! Sets the extension of new archives (".zip").
  void set_archive_extension(const char* extension);
  //! The extension of new archives (".zip").
  [[nodiscard]] const char* archive_extension() const;
  //! All file and folder entries (HashEntry) fill_lists() has made, owned by
  //! the archiver.
  void get_lists(BList*& file_list, BList*& folder_list);
  //! Turns the entries open() read into rows (ListEntry) and adds them to
  //! table(); the HashEntry objects of the new files and folders are also added
  //! to \a fileList and
  //! \a dirList, if given. An archiver that cannot open partially starts
  //! afresh.
  void fill_lists(BList* files = nullptr, BList* dirs = nullptr);
  //! The menu of the format's settings, or NULL for none.
  [[nodiscard]] widgets::Menu* settings_menu() const;
  //! Takes \a menu as the menu of the format's settings.
  void set_settings_menu(std::unique_ptr<widgets::Menu> menu);
  //! The archiver owns its settings menu until the window takes it into a menu
  //! of its own (a menu owns its submenus); settings_menu() stays valid after
  //! that.
  std::unique_ptr<widgets::Menu> release_settings_menu();
  //! Saves which items of the settings menu are marked, in the settings
  //! directory.
  void save_settings_menu();
  //! Builds the default settings menu (build_default_menu()) and marks its
  //! items as saved.
  void load_settings_menu();
  //! Which items of the settings menu are marked, by label (NewGUI port: the
  //! windows keep them in the archive's attribute, where Haiku's version kept
  //! the archived menu).
  void get_settings_state(Message& state) const;
  //! Marks the items of the settings menu as \a state says (see
  //! get_settings_state()).
  void set_settings_state(const Message& state);
  //! The temporary directory, for archivers that need one
  //! (needs_temp_directory()).
  void set_temp_directory_path(const char* path);
  //! The temporary directory, or NULL.
  [[nodiscard]] const char* temp_directory_path() const;
  //! The password for the next operations (supports_password()).
  void set_password(const char* password);
  //! The password set with set_password().
  [[nodiscard]] BString password() const;

  //! Builds the settings menu of the format; the base class has none.
  virtual void build_default_menu();
  //! The columns the format has no data for, as ListEntryField values; none by
  //! default.
  [[nodiscard]] virtual std::vector<int32> hidden_columns() const;
  //! Whether the format has an archive comment (get_comment(), set_comment());
  //! false by default.
  [[nodiscard]] virtual bool supports_comment() const;
  //! Whether the program deletes a folder by its name; otherwise it gets
  //! "folder/*".
  [[nodiscard]] virtual bool supports_folder_entity() const;
  //! Whether adding a file of a name the archive has replaces it.
  [[nodiscard]] virtual bool can_replace_files() const;
  //! Whether fill_lists() can add to the lists, or must start afresh after an
  //! Add().
  [[nodiscard]] virtual bool can_partially_open() const;
  //! Whether the archiver can delete files from an archive.
  [[nodiscard]] virtual bool can_delete_files() const;
  //! Whether the archiver can add empty folders.
  [[nodiscard]] virtual bool can_add_empty_folders() const;
  //! Whether the archiver can add files to an archive.
  [[nodiscard]] virtual bool can_add_files() const;
  //! Whether the archiver can make new archives (rar cannot, lha not with
  //! lhasa); only those are offered for creating.
  [[nodiscard]] virtual bool can_create_archives() const;
  //! Whether the format can encrypt with a password; false by default.
  [[nodiscard]] virtual bool supports_password() const;
  //! Whether open() found the archive encrypted.
  [[nodiscard]] virtual bool password_required() const;
  //! Whether the archiver works in a temporary directory
  //! (set_temp_directory_path()).
  [[nodiscard]] virtual bool needs_temp_directory() const;
  //! Reads the archive comment into \a commentStr (new[], the caller deletes
  //! it; NULL for none).
  virtual status_t get_comment(char*& comment_str);
  //! Writes \a commentStr as the archive comment, with a file in \a
  //! tempDirPath.
  virtual status_t set_comment(char* comment_str, const char* temp_dir_path);

  //! Reads the program's error output \a fp: bzr_done if it is empty or holds
  //! \a escapeLine, otherwise bzr_errstream_found with the text in
  //! error_message().
  virtual status_t read_err_stream(FILE* fp, const char* escape_seq = nullptr);
  //! Appends all of \a fp up to its end to \a str.
  virtual void read_stream(FILE* fp, BString& str) const;
  //! Removes the line break that ends a line fgets() read, if there is one
  //! (Haiku's readers cut the last character whatever it was, before the start
  //! of an empty line too).
  static void strip_newline(char* line);
  //! Empties the fields a reader fills with sscanf(), so that a field the line
  //! does not reach is empty (Haiku's readers kept what was there, or nothing
  //! initialized).
  static void clear_fields(std::initializer_list<char*> fields);
  //! The text from \a offset on, or "" if the text is shorter (Haiku's readers
  //! skipped a prefix of fixed length whether the line had it or not).
  static const char* text_after(const char* text, size_t offset);
  //! Whether the program \a binaryFileName is in a directory of \c PATH; its
  //! path is copied to \a path (B_PATH_NAME_LENGTH bytes), or "" if not.
  static bool is_binary_found(char* path, const char* binary_file_name);

  //! Lists the archive \a ref into the entries fill_lists() takes; only the
  //! paths in the field kPath of \a fileList, if given.
  virtual status_t open(entry_ref* ref, Message* file_list = nullptr) = 0;
  //! Tests the archive; \a output receives the program's report (new[], the
  //! caller deletes it).
  virtual status_t test(char*& output, Messenger* progress_msngr,
                        volatile bool* cancel) = 0;
  //! Creates the archive \a archivePath with the files of \a fileList (field
  //! kPath, relative to \a relativePath); the paths added go into \a
  //! addedPaths.
  virtual status_t create(BPath* archive_path, const char* relative_path,
                          Message* file_list, Message* added_paths,
                          Messenger* progress_msngr, volatile bool* cancel) = 0;
  //! Adds the files of \a fileList (field kPath, relative to \a relativePath)
  //! to the archive; the paths added go into \a addedPaths. \a createMode: the
  //! archive does not exist yet (create()).
  virtual status_t add(bool create_mode, const char* relative_path,
                       Message* file_list, Message* added_paths,
                       Messenger* progress_msngr, volatile bool* cancel) = 0;
  //! Deletes the paths in the field kPath of \a files from the archive; \a
  //! output receives the program's output (new[], the caller deletes it).
  virtual status_t delete_files(char*& output, Message* files,
                                Messenger* progress, volatile bool* cancel) = 0;
  //! Extracts into \a destDir the paths in the field kPath of \a fileList, or
  //! everything without it. With a messenger, the folders and the overwrite
  //! settings of the menu count; without one (for viewing a file) the program
  //! runs quietly.
  virtual status_t extract(entry_ref* dest_dir, Message* file_list,
                           Messenger* progress_msngr,
                           volatile bool* cancel) = 0;

 protected:
  //! Asks the program \a tid to end (SIGTERM), if it still runs.
  static void terminate_thread(thread_id tid);
  //! Waits for the program \a tid while another thread reads its output away,
  //! so that a program writing more than the pipe holds does not wait for a
  //! reader that waits for it; closes the write end and sets it to -1.
  static void wait_reading_away(thread_id tid, int* outdes);
  //! Writes the date of \a timeStruct as the list shows it ("31/12/2026, 11:59
  //! PM").
  static void format_date(char* date_str, size_t buf_size,
                          struct tm* time_struct);
  //! Fills \a timeStruct and \a timeValue from the parts of a date in local
  //! time, as the listings print them (a year of two or four digits).
  static void make_time(struct tm* time_struct, time_t* time_value,
                        const char* day, const char* month, const char* year,
                        const char* hour, const char* min, const char* sec);
  //! Whether the item \a label of the settings menu is marked.
  bool is_marked(const char* label) const;
  //! Reports one file (\a text) to \a progress and waits for the reply; nothing
  //! without a messenger.
  static void send_progress(Messenger* progress, const char* text,
                            const char* error = nullptr);
  //! The number of paths in the field kPath of \a message: 0 without the field
  //! or message, -1 if the field holds something else.
  static int32 count_paths(Message* message);
  //! The path \a index of the field kPath, or NULL.
  static const char* path_at(Message* message, int32 index);
  //! Checks an extraction into \a ref_to_dir: the folder must exist if \a
  //! check_dir (an extraction, not a view), the archive too, and \a message
  //! must hold paths only. bzr_done and the number of paths in \a count, or
  //! the error the extraction returns.
  status_t check_extract(entry_ref* ref_to_dir, Message* message,
                         bool check_dir, int32* count) const;
  //! Removes the spaces at the end of \a str.
  static void trim_trailing_spaces(BString& str);

  // Owned, from strdup()
  char *type_str_,      //!< See archive_type().
      *extension_str_,  //!< See archive_extension().
      *settings_directory_path_{
          nullptr},                //!< See set_settings_directory_path().
      *temp_dir_path_{nullptr};    //!< See temp_directory_path().
  bool password_required_{false};  //!< See password_required().
  BList entries_list_,             //!< The ArchiveEntry objects open() read.
      mime_list_;                  //!< See mime_type_list().
  status_t error_{};               //!< See InitCheck().
  entry_ref archive_ref_;          //!< The archive.
  BPath archive_path_;             //!< The path of the archive.
  Message error_details_;          //!< See error_message().
  widgets::Menu* settings_menu_{nullptr};  //!< See settings_menu().
  PipeMgr pipe_mgr_;                       //!< Runs the programs.

 private:
  // Private functions
  void add_dir_path_to_table(BList* dir_list, const char* path);
  HashEntry* add_file_path_to_table(BList* file_list, const char* path);
  // The parts of fill_lists(): a hash table of the size for entry_count
  // entries, the list entry of a file, the list entries of the folders, and
  // whether a folder of a level starts expanded
  void prepare_hash_table(int32 entry_count);
  void add_file_entry(BList* file_list, ArchiveEntry* entry);
  void add_folder_entries(BList* dir_list);
  [[nodiscard]] bool is_folded_open(uint32 level) const;
  void reset_cache();
  std::shared_ptr<const gfx::Bitmap> bitmap_for_extension(
      const char* str) const;
  void mark_settings_item(const char* label, bool marked);

  // Private members
  HashTable* hash_table_{nullptr};
  BString password_;
  char* cached_path_{nullptr};  // Owned, from strdup()
  BList file_list_, folder_list_;
  std::shared_ptr<const gfx::Bitmap> folder_bmp_, binary_bmp_, html_bmp_,
      text_bmp_, source_bmp_, audio_bmp_, archive_bmp_, package_bmp_, pdf_bmp_,
      image_bmp_;
  std::unique_ptr<widgets::Menu> owned_settings_menu_;
  int8 folding_level_{3};
};

}  // namespace beezer
