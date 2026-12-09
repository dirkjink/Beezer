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

#pragma once

#include <beezer/namespaces.hpp>

#include <Entry.h>
#include <List.h>
#include <OS.h>
#include <Path.h>
#include <String.h>
#include <libbeezer/newgui.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Window.hpp>

#include <memory>
#include <string>
#include <vector>

namespace beezer {
class Archiver;
class ListEntry;
}  // namespace beezer

namespace beezer_app {

class BeezerListView;
class BevelView;
class ImageButton;
class InfoBar;
class LogTextView;
class MainMenu;
class RecentMgr;
class RuleMgr;
class SelectDirPanel;
class StatusWindow;
class ToolBar;
class WindowMgr;

// NewGUI port: the window of an archive. What changed against Haiku's version:
// - The views are placed by a layout: the menu, the tool bar and the info bar
// above a split view
//   with the list and the log (Haiku's SplitPane); the log is hidden by
//   collapsing it.
// - NewGUI's alerts do not wait, so each question goes on when its answer
// arrives as a message
//   (also the confirmations while adding files, a step at a time).
// - The worker threads know the window by its messenger and tell it everything
// by messages;
//   the window does not close while one runs, it cancels it and closes when it
//   is done.
// - The application hands it the archive as a path (kPath of
// msg_open_requested); paths of files
//   to add come in "paths" (NewGUI's file panel), not as entry_refs.
// - Dragging entries out extracts them to a temporary folder first and drags
// the files (Haiku's
//   Tracker told the folder of the drop, and Beezer extracted there); files
//   dropped on the list or the window are added, in the folder of the row
//   dropped on.
// Not ported yet: the archiver menu and the password field in the add panel
// (the system's dialog takes none).
class MainWindow : public BWindow {
 public:
  MainWindow(gfx::Rect frame, WindowMgr* window_mgr, RecentMgr* recent_mgr,
             RecentMgr* extract_mgr, RuleMgr* rule_mgr);
  ~MainWindow() override;
  MainWindow(const MainWindow&) = delete;
  MainWindow& operator=(const MainWindow&) = delete;
  MainWindow(MainWindow&&) = delete;
  MainWindow& operator=(MainWindow&&) = delete;

  // Inherited hooks
  bool QuitRequested() override;
  void MessageReceived(BMessage* message) override;

  // Public hooks
  void load_settings_from_archive(const char* path);
  void load_default_settings();
  const char* archive_path() const;

  // For the tests
  BeezerListView* list_view() const;
  LogTextView* log_view() const;
  bool is_busy() const;

 private:
  // Parts of the destructor: the interface and archiver settings into the
  // archive's attributes, and the archiver's entries that never got into the
  // list
  void save_state_to_archive();
  void delete_unlisted_entries();

  // The handlers of MessageReceived()'s messages
  void on_add_folders(BMessage* message);
  void on_add_items(BMessage* message);
  void on_update_recent();
  void on_open_requested(BMessage* message);
  void on_create_requested(BMessage* message);
  void on_open_slow();
  void on_open_part_two(BMessage* message);
  void on_open_finished();
  void on_answer_open_errors(BMessage* message);
  void on_test_done(BMessage* message);
  void on_answer_test(BMessage* message);
  void on_delete_done(BMessage* message);
  void on_enter(BMessage* message);
  void on_answer_view_many(BMessage* message);
  void on_view_done(BMessage* message);
  void on_actions_extract();
  void on_recent_extract_item(BMessage* message);
  void on_extract_to(BMessage* message);
  void on_extract_done(BMessage* message);
  void on_actions_add();
  void on_ngui(BMessage* message);
  void on_add(BMessage* message);
  void on_count_complete(BMessage* message);
  void on_simple_data(BMessage* message);
  void on_answer_drop_add(BMessage* message);
  void on_answer_add_size(BMessage* message);
  void on_ready_to_add(BMessage* message);
  void on_add_done(BMessage* message);
  void on_add_folders_list(BMessage* message);
  void on_add_items_list(BMessage* message);
  void on_answer_delete(BMessage* message);
  void on_save_comment(BMessage* message);
  void on_file_archive_info();
  void on_file_password();
  void on_answer_password(BMessage* message);
  void on_answer_password_error(BMessage* message);
  void on_answer_new_folder(BMessage* message);
  void on_actions_search_archive();
  void on_answer_search_error();
  void on_edit_copy();
  void on_got_focus();
  void on_answer_save_default(BMessage* message);
  void on_answer_save_archive(BMessage* message);
  void on_save_ark_as_default();
  void on_answer_save_ark_default(BMessage* message);
  void on_save_ark_to_archive();
  void on_answer_save_ark_archive(BMessage* message);
  void on_answer_file_delete(BMessage* message);

  // Thread functions
  static int32 extractor(void* arg);
  static int32 tester(void* arg);
  static int32 deletor(void* arg);
  static int32 adder(void* arg);
  static int32 copier(void* arg);
  static int32 counter(void* arg);
  static int32 viewer(void* arg);
  static int32 opener(void* arg);

  // Private hooks
  void start_thread(thread_func function, const char* name, BMessage* data);
  bool thread_finished();
  void ask(std::unique_ptr<BAlert> alert, uint32 answer_command,
           const BMessage* context = nullptr);
  static void tell(std::unique_ptr<BAlert> alert);
  void log(const char* text, bool new_line = true, bool capitalize = false,
           bool trim = true) const;

  void save_settings_as_defaults() const;
  void save_settings_to_archive(const BMessage* message);
  void save_archiver_to_archive(const BMessage* message);
  bool load_archiver_from_archive(BMessage& state);
  void set_state(const BMessage& msg);
  void get_state(BMessage& msg) const;
  static void cache_state(std::unique_ptr<BMessage>& cache,
                          const BMessage& msg);
  void update_window_manager(bool is_closing = false);
  void update_windows_menu();
  void update_recent_menu();
  void update_extract_menu();
  void update_new_window();
  void add_dynamic_extract_paths(BMenu* menu, bool all_files) const;
  void add_favorite_extract_paths(BMenu* menu, bool all_files) const;
  BString stripped_archive_name() const;
  void toggle_column(int32 field);
  void toggle_tool_bar();
  void toggle_info_bar();
  void toggle_action_log();
  void bar_toggled(BMessage* message);
  void add_tool_bar();
  void add_info_bar();
  void add_list_view();
  void add_log_text_view();
  void update_list_view();
  void update_ui_as_per_selection();
  void update_file_select_needers(bool enable);
  void update_valid_archive_needers(bool enable);
  void update_list_item_needers(bool enable);
  void update_select_needers(bool enable);
  void update_focus_needers(bool enable);
  void update_folder_select_needers(bool enable);
  void activate_ui_for_valid_archive();
  void update_info_bar(int32 count, int64 bytes) const;
  bool setup_archiver(const char* mime_string);
  void add_archiver_menu();
  void init_archiver();
  void adjust_columns();
  std::vector<std::pair<int32, std::string>> searchable_columns() const;
  void search(BMessage* message);
  void open_archive();
  void open_archive_part_two(status_t result);
  void view_files(uint32 what, const BMessage& files);
  void extract_archive(const char* dir_path, bool full_archive);
  static bool is_extract_path_valid(const char* path,
                                    bool throw_alert_error_if_any);
  void show_extract_panel(uint32 what);
  void show_add_panel();
  void delete_files_from_archive();
  // A selected entry into the deletion message and lists: the number of
  // entries to delete; the expanded folders whose sub-items are selected only
  // after the walk go into hack_entries
  int32 add_file_to_delete(ListEntry* sel_entry, BMessage* message,
                           BList* file_list);
  int32 add_folder_to_delete(ListEntry* sel_entry, BMessage* message,
                             BList* file_list, BList* dir_list,
                             std::vector<ListEntry*>* hack_entries);
  void start_delete();
  void cancel_delete();
  void delete_done(BMessage* message);
  void delete_update();
  void remove_entry(ListEntry* entry, size_t& bytes_removed);
  void extract_done(BMessage* message);
  void test_archive();
  void test_done(BMessage* message);
  void clear_delete_lists();
  void set_busy_state(bool on) const;
  void edit_comment(bool fail_if_no_comment);
  void add_new_folder();
  void create_folder(BMessage* message);
  void empty_list_view_if_needed();
  void show_op_not_supported() const;
  static void show_read_only_error();
  void show_ark_path_error() const;
  bool can_write_archive() const;
  bool can_add_files() const;
  const char* make_temp_directory();
  void add_list_entry(ListEntry* entry);
  int32 add_items_from_list(int32 index, int32* total_items);
  int32 add_folders_from_list(int32 index, int32* total_items);
  int32 add_items_from_list(BList* list, int32 index);
  int32 add_folders_from_list(BList* list, int32 index);
  int32 add_folder_to_message(ListEntry* item, BMessage* message,
                              bool count_only_files, BList* file_list = nullptr,
                              BList* dir_list = nullptr,
                              bool skip_files = false);
  bool drag_selection(gfx::Point where);
  void count_complete(BMessage* message);
  void check_add_size();
  void prepare_add();
  void confirm_next_add();
  // The question whether existing is to be replaced by the entry of the same
  // name; last_button is the label of the button that replaces
  BString replace_question(const ListEntry& existing, BEntry& entry,
                           const char* name, const char** last_button) const;
  void confirm_add_answer(int32 which);
  void start_add();

  // Private members
  MainMenu* main_menu_{nullptr};
  ToolBar* tool_bar_{nullptr};
  InfoBar* info_bar_{nullptr};
  BSplitView* split_view_{nullptr};
  BevelView* output_back_view_{nullptr};
  LogTextView* log_text_view_{nullptr};
  ImageButton *new_button_{}, *open_button_{}, *search_button_{},
      *view_button_{}, *add_button_{}, *delete_button_{}, *extract_button_{};
  BeezerListView* list_view_{nullptr};
  std::unique_ptr<SelectDirPanel> extract_to_panel_;
  std::unique_ptr<BFilePanel> add_panel_;
  Archiver* archiver_{nullptr};
  BPath archive_path_;
  BEntry archive_entry_;
  entry_ref archive_ref_;
  bool log_hidden_{false}, bad_archive_{false}, create_mode_{false},
      add_started_{false}, opening_{false}, quit_when_done_{false};
  BDirectory* temp_dir_{nullptr};
  BString temp_dir_path_;
  BList *file_list_{nullptr}, *dir_list_{nullptr}, added_file_list_,
      added_dir_list_;
  std::vector<ListEntry*> delete_file_list_, delete_dir_list_;
  std::unique_ptr<BMessage> pending_delete_;
  WindowMgr* window_mgr_;
  RecentMgr *recent_mgr_, *extract_mgr_;
  RuleMgr* rule_mgr_;
  std::unique_ptr<BMessage> cached_ui_state_, cached_ark_state_,
      search_settings_msg_;
  BMessenger search_wnd_;
  off_t archive_size_{0};
  float tool_bar_height_{0}, info_bar_height_{0};
  BMessenger progress_wnd_, status_wnd_;
  std::unique_ptr<StatusWindow> open_status_wnd_;
  std::unique_ptr<BMessageRunner> open_timer_;
  int32 running_threads_{0};
  volatile bool public_thread_cancel_{false};

  // The add operation while it asks its questions
  std::unique_ptr<BMessage> add_message_;
  std::vector<std::string> add_paths_;
  size_t add_index_{0};
  int32 add_skipped_{0};
  BString add_parent_path_;
  bool add_into_folder_{false};
  int32 drag_count_{0};
};

}  // namespace beezer_app
