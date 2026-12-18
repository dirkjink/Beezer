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

#include <beezer/main_window.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/archiver_mgr.hpp>
#include <beezer/ark_info_window.hpp>
#include <beezer/barber_pole.hpp>
#include <beezer/beezer_list_view.hpp>
#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/comment_window.hpp>
#include <beezer/fs_utils/fs_utils.hpp>
#include <beezer/image_button.hpp>
#include <beezer/info_bar.hpp>
#include <beezer/input_alert.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/local_utils.hpp>
#include <beezer/log_text_view.hpp>
#include <beezer/log_window.hpp>
#include <beezer/main_menu.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/progress_window.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/rule_mgr.hpp>
#include <beezer/search_window.hpp>
#include <beezer/select_dir_panel.hpp>
#include <beezer/status_window.hpp>
#include <beezer/tool_bar.hpp>
#include <beezer/ui_constants.hpp>
#include <beezer/window_mgr.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <File.h>
#include <FindDirectory.h>
#include <Node.h>
#include <NodeInfo.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
#include <SupportDefs.h>
#include <TypeConstants.h>
#include <fs_attr.h>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers.hpp>
#include <libbeezer/hash_table.hpp>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/clock.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/layout/split_view.hpp>
#include <libngui/message.hpp>
#include <libngui/message_runner.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/file_panel.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/separator_item.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's WEXITSTATUS, WIFEXITED
#include <sys/statvfs.h>
#include <sys/wait.h>

namespace beezer_app {

namespace {

// NewGUI port: the fields and messages of the worker threads and of the
// questions; the threads know the window by its messenger
const char* const window_messenger = "bzr:window";
const char* const paths_field =
    "paths";  // paths of files (NewGUI: UTF-8 strings)
const char* const which_field = "which";  // the button of an alert

const uint32 msg_log_text = 'lgtx';   // a thread's line for the log
const uint32 msg_view_done = 'vwdn';  // _viewer is done
const uint32 msg_open_slow =
    'opsl';  // opening takes long: show the status window
const uint32 msg_answer_open_errors = 'aoer';
const uint32 msg_answer_view_many = 'avmn';
const uint32 msg_answer_add_size = 'aads';
const uint32 msg_answer_add_confirm = 'aacf';
const uint32 msg_answer_delete = 'adel';
const uint32 msg_answer_test = 'atst';
const uint32 msg_answer_file_delete = 'afdl';
const uint32 msg_answer_save_default = 'asdf';
const uint32 msg_answer_save_archive = 'asar';
const uint32 msg_answer_save_ark_default = 'asad';
const uint32 msg_answer_save_ark_archive = 'asaa';
const uint32 msg_answer_critical = 'acrt';
const uint32 msg_answer_drop_add = 'adra';
const uint32 msg_answer_password = 'apwd';
const uint32 msg_answer_search_error = 'aser';
const uint32 msg_answer_new_folder = 'anfd';
const uint32 msg_answer_password_error = 'apwe';

std::unique_ptr<widgets::Alert> make_alert(
    const char* title, const char* text, const char* button1,
    const char* button2 = nullptr, const char* button3 = nullptr,
    widgets::AlertType type = widgets::AlertType::info,
    widgets::ButtonSpacing spacing = widgets::ButtonSpacing::even) {
  return std::make_unique<widgets::Alert>(
      title, text, button1, button2 != nullptr ? button2 : "",
      button3 != nullptr ? button3 : "", ButtonWidth::as_usual, spacing, type);
}

int32 count_values(const Message& message, const char* name) {
  for (const FieldInfo& info : message.fields()) {
    if (info.name == name) {
      return info.count;
    }
  }
  return 0;
}

BString string_at(const Message& message, const char* name, int32 index) {
  auto value = message.find_string(name, index);
  return value.has_value() ? BString(std::string(*value).c_str()) : BString();
}

BString leaf_of(const char* path) {
  const BPath buf_path(path);
  return {buf_path.Leaf() != nullptr ? buf_path.Leaf() : ""};
}

// Moves a file or folder to the desktop's trash (gio, as the file managers do);
// false if that failed
bool move_to_trash(const char* path) {
  const std::optional<pid_t> pid = spawn_program({"gio", "trash", path});
  if (!pid) {
    return false;
  }

  int status = 0;
  while (waitpid(*pid, &status, 0) < 0 && errno == EINTR) {
    ;
  }
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// What happens to an entry that the archive has already
enum class ReplaceAnswer : uint8 { replace, skip, ask };

// The answer of the preference pf_replace_files (warn_type): 0 = never
// replace, 1 = ask before replacing, 2 = replace without asking, 3 = replace
// if the file being added is newer; folders have no time stamps to compare,
// so 3 replaces them as well
ReplaceAnswer replace_answer(int8 warn_type, bool is_folder,
                             time_t existing_time, time_t new_time) {
  switch (warn_type) {
    case 0:
      return ReplaceAnswer::skip;
    case 2:
      return ReplaceAnswer::replace;
    case 3:
      return is_folder || new_time > existing_time ? ReplaceAnswer::replace
                                                   : ReplaceAnswer::skip;
    default:
      return ReplaceAnswer::ask;
  }
}

}  // namespace

// --- Inherited Hooks ---

MainWindow::MainWindow(gfx::Rect frame, WindowMgr* window_mgr,
                       RecentMgr* recent_mgr, RecentMgr* extract_mgr,
                       RuleMgr* rule_mgr)
    : Window(frame, str(s_untitled), WindowLook::titled, WindowFeel::normal,
             {}),

      window_mgr_(window_mgr),
      recent_mgr_(recent_mgr),
      extract_mgr_(extract_mgr),
      rule_mgr_(rule_mgr) {
  // NewGUI port: the views are placed by a layout, from top to bottom: the
  // menu, the tool bar, the info bar and the split view with the list and the
  // log (the order of construction is still the one Haiku's version needed)
  auto main_menu = std::make_unique<MainMenu>(bounds());
  main_menu_ = main_menu.get();
  add_tool_bar();
  add_info_bar();
  add_list_view();
  add_log_text_view();

  auto split_view =
      std::make_unique<layout::SplitView>(layout::Orientation::vertical, 0);
  split_view_ = split_view.get();
  split_view_->set_view_color(background_color);
  split_view_->set_splitter_size(8);
  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .add(std::move(main_menu))
      .add(std::unique_ptr<View>(tool_bar_))
      .add(std::unique_ptr<View>(info_bar_))
      .add(std::move(split_view));
  split_view_->add_view(std::unique_ptr<View>(list_view_), 62);
  split_view_->add_view(std::unique_ptr<View>(output_back_view_), 38);
  split_view_->set_collapsible(0, false);
  split_view_->set_collapsible(1, true);
  log_text_view_->set_context_menu(main_menu_->log_context_menu.get());
  list_view_->set_drag_handler(
      [this](gfx::Point where) { return drag_selection(where); });

  // Disable things we need to like toolbar commands etc.
  update_file_select_needers(false);
  update_select_needers(false);
  update_valid_archive_needers(false);
  update_list_item_needers(false);

  // Center window on-screen if its the first window
  if (window_mgr_->count_windows() == 0) {
    center_on_screen();
  }

  // Constrain the width and height of the window
  set_size_limits(tool_bar_->inner_frame().x1 - 2, layout::size_unlimited,
                  main_menu_->frame().height() + tool_bar_height_ + 157,
                  layout::size_unlimited);
  list_view_->make_focus(true);
}

void MainWindow::save_state_to_archive() {
  // only an actual archive
  if (archiver_ == nullptr) {
    return;
  }

  // Save interface state to archive if prefs allows it
  if (prefs_state().find_bool_def(pf_store_ui, false)) {
    save_settings_to_archive(nullptr);
  } else if (cached_ui_state_) {
    // In case the attrs are blown away by add-on after an add/delete
    save_settings_to_archive(cached_ui_state_.get());
  }

  // Save archiver settings if needed
  if (prefs_state().find_bool_def(pf_store_ark, false)) {
    save_archiver_to_archive(nullptr);
  } else if (cached_ark_state_) {
    // In case the attrs are blown away by add-on after an add/delete
    save_archiver_to_archive(cached_ark_state_.get());
  }
}

void MainWindow::delete_unlisted_entries() {
  // NewGUI port: the list owns the entries in it; those the archiver made that
  // never got into the list are deleted here (Haiku's version leaked them)
  if (file_list_ == nullptr || dir_list_ == nullptr) {
    return;
  }
  for (BList* list : {file_list_, dir_list_}) {
    for (int32 i = 0; i < list->CountItems(); i++) {
      ListEntry* entry = static_cast<HashEntry*>(list->ItemAtFast(i))->clv_item;
      if (entry != nullptr && !entry->m_added) {
        delete entry;
      }
    }
  }
}

MainWindow::~MainWindow() {
  save_state_to_archive();

  if (progress_wnd_.is_valid()) {
    (void)progress_wnd_.send_message(msg_stop_operation);
  }
  if (status_wnd_.is_valid()) {
    (void)status_wnd_.send_message(msg_close);
  }
  if (search_wnd_.is_valid()) {
    (void)search_wnd_.send_message(msg_quit_requested);
  }

  // The search settings of the last search stay for the next window
  if (search_settings_msg_ &&
      prefs_windows().find_bool_def(pf_search_wnd, false)) {
    (void)prefs_windows().remove_name(pf_search_wnd_frame);
    (void)prefs_windows().add_message(pf_search_wnd_frame,
                                      *search_settings_msg_);
  }

  delete_unlisted_entries();

  // The rows are destroyed with the window's views; the archiver's table only
  // points to them
  delete archiver_;
  archiver_ = nullptr;

  update_window_manager(true);
  (void)app_messenger().send_message(msg_unreg_window);

  // Do it in the destructor so that when LARGE temp dir exists, the window will
  // appear closed but (Deskbar entry will remain) we will clean up after that
  if (temp_dir_ != nullptr) {
    remove_directory(temp_dir_);
    delete temp_dir_;
  }
}

bool MainWindow::quit_requested() {
  // NewGUI port: a worker thread uses the archiver and tells the window when it
  // is done, so the window stays until then: the threads are canceled and the
  // window closes after them
  if (running_threads_ > 0 || opening_) {
    quit_when_done_ = true;
    public_thread_cancel_ = true;
    if (progress_wnd_.is_valid()) {
      (void)progress_wnd_.send_message(msg_stop_operation);
    }
    if (status_wnd_.is_valid()) {
      (void)status_wnd_.send_message(msg_stop_operation);
    }
    return false;
  }

  return Window::quit_requested();
}

const char* MainWindow::archive_path() const {
  return archive_path_.Path() != nullptr ? archive_path_.Path() : "";
}

BeezerListView* MainWindow::list_view() const { return list_view_; }

LogTextView* MainWindow::log_view() const { return log_text_view_; }

bool MainWindow::is_busy() const { return running_threads_ > 0 || opening_; }

void MainWindow::start_thread(thread_func function, const char* name,
                              Message* data) {
  (void)data->add_messenger(window_messenger, Messenger(this));
  const thread_id thread =
      spawn_thread(function, name, B_NORMAL_PRIORITY, (void*)data);
  if (thread < 0) {
    delete data;
    return;
  }
  running_threads_++;
  resume_thread(thread);
}

bool MainWindow::thread_finished() {
  // Called with each thread's last message; true if the window goes on (it
  // closes if it was asked to while the thread ran)
  if (running_threads_ > 0) {
    running_threads_--;
  }
  if (quit_when_done_ && running_threads_ == 0 && !opening_) {
    (void)post_message(msg_quit_requested);
    return false;
  }
  return true;
}

void MainWindow::ask(std::unique_ptr<widgets::Alert> alert,
                     uint32 answer_command, const Message* context) {
  // NewGUI port: the alert does not wait; its answer comes as answerCommand
  // with the button in "which" (and the fields of context)
  auto answer =
      std::make_unique<Message>(context != nullptr ? *context : Message());
  answer->what = answer_command;
  (void)widgets::Alert::go(
      std::move(alert),
      std::make_unique<Invoker>(std::move(answer), Messenger(this)));
}

void MainWindow::tell(std::unique_ptr<widgets::Alert> alert) {
  (void)widgets::Alert::go(std::move(alert));
}

void MainWindow::log(const char* text, bool new_line, bool capitalize,
                     bool trim) const {
  log_text_view_->add_text(text, new_line, capitalize, trim);
}

void MainWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_add_folders: {
      on_add_folders(message);
      break;
    }

    case msg_add_items: {
      on_add_items(message);
      break;
    }

    case msg_broadcast_status: {
      // Called from WindowMgr when some other windows modified
      update_windows_menu();
      break;
    }

    case msg_update_recent: {
      on_update_recent();
      break;
    }

    case msg_update_interface: {
      // Called from the application when prefs are closed
      tool_bar_->redraw();
      info_bar_->redraw();
      update_list_view();
      break;
    }

    case msg_switch_window: {
      // NewGUI port: the item of the windows menu is sent to the window to
      // activate
      activate(true);
      break;
    }

    case msg_open_requested: {
      on_open_requested(message);
      break;
    }

    case msg_create_requested: {
      on_create_requested(message);
      break;
    }

    case msg_open_slow: {
      on_open_slow();
      break;
    }

    case msg_open_part_two: {
      on_open_part_two(message);
      break;
    }

    case msg_open_finished: {
      on_open_finished();
      break;
    }

    case msg_answer_open_errors: {
      on_answer_open_errors(message);
      break;
    }

    case msg_actions_test: {
      test_archive();
      break;
    }

    case msg_test_done: {
      on_test_done(message);
      break;
    }

    case msg_answer_test: {
      on_answer_test(message);
      break;
    }

    case msg_delete_done: {
      on_delete_done(message);
      break;
    }

    case msg_toggle_toolbar: {
      // User chose this menu item to show/hide the toolbar
      toggle_tool_bar();
      break;
    }

    case msg_toggle_infobar: {
      // User chose this menu item to show/hide the infobar
      toggle_info_bar();
      break;
    }

    case msg_toggle_log: {
      toggle_action_log();
      break;
    }

    case msg_toolbar_toggled:
    case msg_infobar_toggled: {
      // User has hidden/unhidden the toolbar/infobar object which has sent us
      // this message
      bar_toggled(message);
      break;
    }

    case msg_selection_changed: {
      update_ui_as_per_selection();
      update_info_bar(message->get_int32(count_field, 0),
                      message->get_int64(bytes_field, 0));
      break;
    }

    case msg_enter:
    case msg_actions_view:
    case msg_actions_open_with: {
      on_enter(message);
      break;
    }

    case msg_answer_view_many: {
      on_answer_view_many(message);
      break;
    }

    case msg_log_text: {
      // A line from a thread
      log(std::string(message->get_string(text_field, "")).c_str(),
          message->get_bool("new_line", true), false, false);
      break;
    }

    case msg_view_done: {
      on_view_done(message);
      break;
    }

    case msg_actions_extract: {
      on_actions_extract();
      break;
    }

    case msg_actions_extract_to:
    case msg_actions_extract_selected: {
      show_extract_panel(message->what);
      break;
    }

    case msg_recent_extract_item: {
      on_recent_extract_item(message);
      break;
    }

    case msg_extract_to:
    case msg_extract_selected_to: {
      on_extract_to(message);
      break;
    }

    case msg_extract_done: {
      on_extract_done(message);
      break;
    }

    case msg_actions_add: {
      on_actions_add();
      break;
    }

    case ngui::msg_cancel: {
      on_ngui(message);
      break;
    }

    case msg_add: {
      on_add(message);
      break;
    }

    case msg_count_complete: {
      on_count_complete(message);
      break;
    }

    case msg_simple_data: {
      on_simple_data(message);
      break;
    }

    case msg_answer_drop_add: {
      on_answer_drop_add(message);
      break;
    }

    case msg_answer_add_size: {
      on_answer_add_size(message);
      break;
    }

    case msg_answer_add_confirm: {
      confirm_add_answer(message->get_int32(which_field, 0));
      break;
    }

    case msg_ready_to_add: {
      on_ready_to_add(message);
      break;
    }

    case msg_add_done: {
      on_add_done(message);
      break;
    }

    case msg_answer_critical: {
      (void)post_message(msg_file_close);
      break;
    }

    case msg_add_folders_list: {
      on_add_folders_list(message);
      break;
    }

    case msg_add_items_list: {
      on_add_items_list(message);
      break;
    }

    case msg_actions_delete: {
      delete_files_from_archive();
      break;
    }

    case msg_answer_delete: {
      on_answer_delete(message);
      break;
    }

    case msg_file_new:
    case msg_file_open:
    case msg_file_about:
    case msg_edit_preferences:
    case msg_file_help: {
      (void)app_messenger().send_message(*message);
      break;
    }

    case msg_tools_file_splitter:
    case msg_tools_file_joiner: {
      Message tool_msg(*message);
      (void)tool_msg.add_string(paths_field, archive_path());
      (void)app_messenger().send_message(tool_msg);
      break;
    }

    case msg_file_quit: {
      (void)app_messenger().send_message(msg_quit_requested);
      break;
    }

    case msg_file_close: {
      (void)post_message(msg_quit_requested);
      break;
    }

    case msg_actions_comment: {
      edit_comment(message->get_bool(fail_on_null_field, false));
      break;
    }

    case msg_save_comment: {
      on_save_comment(message);
      break;
    }

    case msg_file_archive_info: {
      on_file_archive_info();
      break;
    }

    case msg_file_password: {
      on_file_password();
      break;
    }

    case msg_answer_password: {
      on_answer_password(message);
      break;
    }

    case msg_answer_password_error: {
      on_answer_password_error(message);
      break;
    }

    case msg_actions_create_folder: {
      add_new_folder();
      break;
    }

    case msg_answer_new_folder: {
      on_answer_new_folder(message);
      break;
    }

    case msg_actions_search_archive: {
      on_actions_search_archive();
      break;
    }

    case msg_search_closed: {
      // Cache the search settings so we can pass it to the SearchWindow next
      // time
      search_settings_msg_ = std::make_unique<Message>(*message);
      search_wnd_ = Messenger();
      break;
    }

    case msg_search: {
      search(message);
      break;
    }

    case msg_answer_search_error: {
      on_answer_search_error();
      break;
    }

    case msg_log_context_copy: {
      log_text_view_->copy();
      break;
    }

    case msg_edit_copy: {
      on_edit_copy();
      break;
    }

    case msg_got_focus: {
      on_got_focus();
      break;
    }

    case msg_context_copy: {
      list_view_->copy_to_clipboard(';');
      break;
    }

    case msg_edit_select_all:
      list_view_->send_selection_message(true);
      list_view_->select_all();
      break;
    case msg_edit_select_all_dirs:
      list_view_->send_selection_message(true);
      list_view_->select_all_ex(true);
      break;
    case msg_edit_select_all_files:
      list_view_->send_selection_message(true);
      list_view_->select_all_ex(false);
      break;
    case msg_edit_deselect_all:
      list_view_->send_selection_message(true);
      list_view_->deselect_all();
      break;
    case msg_edit_invert_selection:
      list_view_->send_selection_message(true);
      list_view_->invert_selection();
      break;
    case msg_edit_expand_all:
    case msg_edit_collapse_all: {
      list_view_->toggle_all_super_items(message->what == msg_edit_expand_all);
      break;
    }

    case msg_edit_expand_selected:
    case msg_edit_collapse_selected: {
      list_view_->toggle_selected_super_items(message->what ==
                                              msg_edit_expand_selected);
      break;
    }

    case msg_context_select: {
      list_view_->select_sub_items_of_selection(true);
      break;
    }

    case msg_context_deselect: {
      list_view_->select_sub_items_of_selection(false);
      break;
    }

    case bzr_menuitem_selected: {
      // An archiver's menu item has been toggled (we should toggle it to be
      // precise); the item must still be one of the archiver's menu
      toggle_archiver_menu_item(archiver_, message);
      break;
    }

    case msg_save_as_default: {
      auto alert = make_alert(app_title, str(s_save_as_default_confirm),
                              str(s_dont_save), str(s_save));
      alert->set_shortcut(0, keys::escape);
      ask(std::move(alert), msg_answer_save_default);
      break;
    }

    case msg_answer_save_default: {
      on_answer_save_default(message);
      break;
    }

    case msg_save_to_archive: {
      auto alert = make_alert(app_title, str(s_save_to_archive_confirm),
                              str(s_dont_save), str(s_save));
      alert->set_shortcut(0, keys::escape);
      ask(std::move(alert), msg_answer_save_archive);
      break;
    }

    case msg_answer_save_archive: {
      on_answer_save_archive(message);
      break;
    }

    case msg_save_ark_as_default: {
      on_save_ark_as_default();
      break;
    }

    case msg_answer_save_ark_default: {
      on_answer_save_ark_default(message);
      break;
    }

    case msg_save_ark_to_archive: {
      on_save_ark_to_archive();
      break;
    }

    case msg_answer_save_ark_archive: {
      on_answer_save_ark_archive(message);
      break;
    }

    case msg_toggle_column_size:
      toggle_column(field_size);
      break;
    case msg_toggle_column_packed:
      toggle_column(field_packed);
      break;
    case msg_toggle_column_ratio:
      toggle_column(field_ratio);
      break;
    case msg_toggle_column_path:
      toggle_column(field_path);
      break;
    case msg_toggle_column_date:
      toggle_column(field_date);
      break;
    case msg_toggle_column_method:
      toggle_column(field_method);
      break;
    case msg_toggle_column_crc:
      toggle_column(field_crc);
      break;

    case msg_file_delete: {
      auto confirm = make_alert(
          "", str(s_delete_archive_warning), str(s_no_dont_delete),
          str(s_yes_delete), str(s_move_to_trash), widgets::AlertType::warning,
          widgets::ButtonSpacing::offset);
      confirm->set_shortcut(0, keys::escape);
      ask(std::move(confirm), msg_answer_file_delete);
      break;
    }

    case msg_answer_file_delete: {
      on_answer_file_delete(message);
      break;
    }

    case msg_log_context_clear:
      log_text_view_->set_text("");
      break;

    default:
      Window::message_received(message);
  }
}

void MainWindow::on_add_folders(Message* message) {
  int32 i = 0;
  int32 total_items = 0;
  if (!message->has_int32("start_index")) {
    i = 0L;
    archiver_->fill_lists();
    archiver_->get_lists(file_list_, dir_list_);
  } else {
    i = message->get_int32("start_index", 0);
  }

  i = add_folders_from_list(i, &total_items);

  // Bug-fix it should be < not <= -Bug was found when opening BeIDE.zip
  if (i < total_items) {
    (void)message->set_int32("start_index", i);
    (void)post_message(*message);
  } else {
    (void)post_message(msg_add_items);
  }
}

void MainWindow::on_add_items(Message* message) {
  int32 total_items = 0;
  int32 i = message->get_int32("start_index", 0);
  i = add_items_from_list(i, &total_items);

  // Check if all items have been added
  if (i < total_items) {
    (void)message->set_int32("start_index", i);
    (void)post_message(*message);
  } else {
    // Calculate the total size of the archive
    for (int32 j = 0; j < total_items; j++) {
      ListEntry* item =
          static_cast<HashEntry*>(file_list_->ItemAtFast(j))->clv_item;
      if (item != nullptr) {
        archive_size_ += item->m_length;
      }
    }

    info_bar_->update_files_display(0L, total_items + dir_list_->CountItems(),
                                    true);
    info_bar_->update_bytes_display(0L, archive_size_, true);
    set_busy_state(false);
    (void)post_message(msg_open_finished);
  }
}

void MainWindow::on_update_recent() {
  // Called from WindowMgr (see OpenArchivePartTwo) when some file has been
  // opened and we need to add it to our recent file list or when
  // Preferences window is closed
  update_recent_menu();
  if (archiver_ != nullptr) {
    update_extract_menu();
  }
}

void MainWindow::on_open_requested(Message* message) {
  // Open file notifications come here from the application
  const BString path = string_at(*message, path_field, 0);
  if (path.Length() == 0) {
    return;
  }

  archive_path_.SetTo(path.String());
  archive_entry_.SetTo(path.String());
  archive_entry_.GetRef(&archive_ref_);
  set_title(archive_path_.Leaf());
  open_archive();
  if (archiver_ == nullptr) {
    // NewGUI port: the application learns of the failed open from
    // msg_unreg_window
    (void)post_message(msg_quit_requested);
  }
}

void MainWindow::on_create_requested(Message* message) {
  // A new archive (from the application): the archiver of its type, then
  // the files to add; the archive comes into being with them
  if (archiver_ != nullptr) {
    return;
  }

  status_t result = 0;
  const BString type = string_at(*message, text_field, 0);
  archiver_ = new_archiver(type.String(), false, &result);
  if (archiver_ == nullptr) {
    (void)post_message(msg_quit_requested);
    return;
  }

  create_mode_ = true;
  const BPath path(string_at(*message, "directory", 0).String(),
                   string_at(*message, "name", 0).String());
  archive_path_ = path;
  archive_entry_.SetTo(archive_path_.Path());
  archive_entry_.GetRef(&archive_ref_);
  set_title(archive_path_.Leaf());
  update_window_manager();
  init_archiver();
  (void)post_message(msg_actions_add);
}

void MainWindow::on_open_slow() {
  // Opening takes long: show the status window, which keeps the window from
  // closing under the thread (Haiku's version polled the thread for 1.6
  // seconds)
  if (opening_ && open_status_wnd_) {
    open_status_wnd_->show();
    if (auto messenger = Looper::run(std::move(open_status_wnd_))) {
      status_wnd_ = *messenger;
    }
  }
  open_status_wnd_.reset();
}

void MainWindow::on_open_part_two(Message* message) {
  opening_ = false;
  if (!thread_finished()) {
    return;
  }
  open_archive_part_two(message->get_int32(result_field, bzr_done));
  (void)post_message(msg_add_folders);
}

void MainWindow::on_open_finished() {
  // Output that an error occurred while reading the archive
  if (bad_archive_) {
    // Mimetypes are correct but archive is corrupted/buggy
    const Message* msg = archiver_->error_message();
    if (msg->has_string(error_string_field)) {
      log(str(s_loading_error), false, false, false);
      auto err_alert =
          make_alert("Error", str(s_view_errors_now), str(s_view_error),
                     str(s_cancel), nullptr, widgets::AlertType::stop);
      err_alert->set_shortcut(1L, keys::escape);
      ask(std::move(err_alert), msg_answer_open_errors);
    }
  } else {
    log(str(s_loading_done), false, false, false);
  }

  if (archiver_->supports_password() && archiver_->password_required()) {
    log(str(s_password_found), true, false, false);
  }

  activate_ui_for_valid_archive();

  // NewGUI port: the window shows the comment itself (Haiku's application
  // asked it to after the open)
  if (prefs_misc().find_bool_def(pf_show_comment_on_open, true)) {
    edit_comment(true);
  }
}

void MainWindow::on_answer_open_errors(Message* message) {
  if (message->get_int32(which_field, -1) == 0L) {
    BString err_window_title = str(s_errors_and_warnings);
    err_window_title << title().c_str();
    const BString err_string =
        string_at(*archiver_->error_message(), error_string_field, 0);
    auto log_window = std::make_unique<LogWindow>(
        Messenger(this), err_window_title.String(), err_string.String());
    log_window->show();
    (void)Looper::run(std::move(log_window));
  }
}

void MainWindow::on_test_done(Message* message) {
  if (thread_finished()) {
    test_done(message);
  }
}

void MainWindow::on_answer_test(Message* message) {
  if (message->get_int32(which_field, -1) == 0L) {
    const status_t result = message->get_int32(result_field, bzr_done);
    BString window_title =
        (result == bzr_errstream_found ? str(s_errors_and_warnings)
                                       : str(s_test_results));
    window_title << title().c_str();
    const BString test_result = string_at(*message, text_field, 0);
    auto log_window = std::make_unique<LogWindow>(
        Messenger(this), window_title.String(), test_result.String());
    log_window->show();
    (void)Looper::run(std::move(log_window));
  }
}

void MainWindow::on_delete_done(Message* message) {
  if (thread_finished()) {
    delete_done(message);
  }
}

void MainWindow::on_enter(Message* message) {
  if (archiver_ == nullptr) {
    return;
  }

  const bool is_super = message->get_bool(super_item_field, false);
  if (is_super && message->what == msg_enter) {
    return;
  }

  Message view_msg(message->what != msg_enter ? message->what
                                              : msg_actions_view);
  int32 file_count = 0L;
  for (ListEntry* sel_entry : list_view_->selection()) {
    if (!sel_entry->is_super_item()) {
      (void)view_msg.add_string(path_field, sel_entry->full_path.String());
      file_count++;
    }
  }

  if (file_count == 0) {
    return;
  }

  if (file_count > 10) {
    BString confirm_str = str(s_many_files_to_view);
    confirm_str.ReplaceFirst("%ld", std::to_string(file_count).c_str());
    auto confirm_alert =
        make_alert("confirm", confirm_str.String(), str(s_yes_view), str(s_no),
                   nullptr, widgets::AlertType::warning);
    confirm_alert->set_shortcut(1, keys::escape);
    (void)view_msg.add_int32("bzr:what", (int32)view_msg.what);
    ask(std::move(confirm_alert), msg_answer_view_many, &view_msg);
    return;
  }

  view_files(view_msg.what, view_msg);
}

void MainWindow::on_answer_view_many(Message* message) {
  if (message->get_int32(which_field, 1) == 0) {
    view_files(
        static_cast<uint32>(message->get_int32("bzr:what", msg_actions_view)),
        *message);
  }
}

void MainWindow::on_view_done(Message* message) {
  if (!thread_finished()) {
    return;
  }
  if (message->get_int32(result_field, bzr_done) == bzr_password_error) {
    extract_done(message);
  }
}

void MainWindow::on_actions_extract() {
  // Get the extract path from prefs, if none call msg_actions_extract_to
  BString extract_dir_path;
  if (prefs_paths().has_bool(pf_use_ark_dir)) {
    if (prefs_paths().get_bool(pf_use_ark_dir, false)) {
      BPath ark_dir_path;
      archive_path_.GetParent(&ark_dir_path);
      extract_dir_path = ark_dir_path.Path();
    } else {
      extract_dir_path =
          std::string(prefs_paths().get_string(pf_def_extract_path, ""))
              .c_str();
    }
  }

  if (extract_dir_path.Length() == 0) {
    (void)post_message(msg_actions_extract_to);
    return;
  }

  if (!is_extract_path_valid(extract_dir_path.String(), true)) {
    return;
  }

  Message extract_msg(msg_extract_to);
  (void)extract_msg.add_string(paths_field, extract_dir_path.String());
  (void)extract_msg.add_bool(
      dynamic_field,
      true);  // Prevent this path from being added to recent paths
  (void)post_message(extract_msg);
}

void MainWindow::on_recent_extract_item(Message* message) {
  // NewGUI port: the item has its path (kPath) and whether it extracts all
  // (kAllFiles), Haiku's version looked at the item's label and its menu
  const BString path = string_at(*message, path_field, 0);
  const bool all_files = message->get_bool(all_files_field, true);
  if (path.Length() == 0 || !is_extract_path_valid(path.String(), true)) {
    return;
  }

  Message extract_msg(all_files ? msg_extract_to : msg_extract_selected_to);
  (void)extract_msg.add_string(paths_field, path.String());
  if (message->has_bool(dynamic_field)) {
    (void)extract_msg.add_bool(
        dynamic_field,
        true);  // This prevents adding this to recent extract paths
  }
  (void)post_message(extract_msg);
}

void MainWindow::on_extract_to(Message* message) {
  const BString path = string_at(*message, paths_field, 0);
  if (path.Length() == 0) {
    return;
  }

  const bool all_files = message->what == msg_extract_to;
  if (!message->has_bool(dynamic_field)) {
    extract_mgr_->add_path(path.String());
    update_extract_menu();
    window_mgr_->update_from(Messenger(this), Message(msg_update_recent), true);
  }

  extract_archive(path.String(), all_files);
}

void MainWindow::on_extract_done(Message* message) {
  if (thread_finished()) {
    extract_done(message);
  }
}

void MainWindow::on_actions_add() {
  if (archiver_ == nullptr || (!can_add_files() && !create_mode_)) {
    return;
  }

  if (!can_write_archive()) {
    return;
  }

  // NOTE: do NOT add check here to see if the archive exists or not because
  // it need not (eg: while creating archives)    -- bugfix 0.05
  add_started_ = false;
  show_add_panel();
}

void MainWindow::on_ngui(Message* message) {
  if (std::cmp_equal(message->get_int32("old_what", 0), msg_add) &&
      create_mode_ && !add_started_) {
    (void)post_message(msg_file_close);
  }
}

void MainWindow::on_add(Message* message) {
  add_started_ = true;
  if (archiver_ == nullptr || count_values(*message, paths_field) == 0 ||
      running_threads_ > 0) {
    return;
  }

  // Entries dragged out of this archive are not added to it again
  if (message->get_string(drag_archive_field, "") ==
      std::string_view(archive_path())) {
    return;
  }

  if (!can_write_archive()) {
    return;
  }

  if (!can_add_files() && !create_mode_) {
    return;
  }

  // While this thread counts the directories and files sizes in message, we
  // setup a blocker-status window so that it shows barber pole PLUS blocks
  // our MainWindow preventing the user from doing other operations (2-in-1)
  // ! Plus user can cancel the operation - (3-in-1) !! Yay!
  public_thread_cancel_ = false;
  auto status_wnd = std::make_unique<StatusWindow>(
      str(s_preparing_for_add), Messenger(this), str(s_gathering_info),
      &public_thread_cancel_);
  status_wnd->show();
  if (auto messenger = Looper::run(std::move(status_wnd))) {
    status_wnd_ = *messenger;
  }

  auto* count_msg = new Message(*message);
  (void)count_msg->add_pointer(cancel_field, (void*)(&public_thread_cancel_));
  (void)count_msg->add_messenger(status_ptr_field, status_wnd_);
  start_thread(counter, "_counter", count_msg);
}

void MainWindow::on_count_complete(Message* message) {
  if (thread_finished()) {
    count_complete(message);
  }
}

void MainWindow::on_simple_data(Message* message) {
  // Files dropped on the window, not on the list: added at the top
  if (message->was_dropped() && message->has_string(paths_field)) {
    Message add(*message);
    add.what = msg_add;
    (void)add.set_string(drop_folder_field, "");
    (void)post_message(add);
  }
}

void MainWindow::on_answer_drop_add(Message* message) {
  if (message->get_int32(which_field, 1) == 0) {
    check_add_size();
  } else {
    add_message_.reset();
  }
}

void MainWindow::on_answer_add_size(Message* message) {
  if (message->get_int32(which_field, 1) == 1) {
    add_message_.reset();
    if (create_mode_) {
      (void)post_message(msg_file_close);
    }
    return;
  }
  prepare_add();
}

void MainWindow::on_ready_to_add(Message* message) {
  // From _copier, or directly from start_add() when the files are added at
  // the top
  if (!message->get_bool("bzr:direct", false) && !thread_finished()) {
    return;
  }

  const status_t result = message->get_int32(result_field, bzr_done);
  if (result == bzr_cancel) {
    log(str(s_copying_canceled), false, false, false);
    return;
  }

  if (std::cmp_not_equal(result, msg_skipped)) {
    log(str(s_copying_done), false, false, false);
  }

  auto* add_msg = new Message(*message);
  add_msg->what = msg_actions_add;
  (void)add_msg->set_string(progress_action_field, str(s_adding));
  (void)add_msg->set_string(preparing_field, str(s_preparing_for_add));
  (void)add_msg->remove_name(progress_messenger_field);
  (void)add_msg->remove_name(cancel_field);
  (void)add_msg->remove_name(window_messenger);

  volatile bool* cancel = nullptr;
  auto progress_wnd =
      std::make_unique<ProgressWindow>(Messenger(this), add_msg, cancel);
  progress_wnd->show();
  if (auto messenger = Looper::run(std::move(progress_wnd))) {
    progress_wnd_ = *messenger;
  }

  (void)add_msg->add_pointer(archiver_ptr_field, (void*)archiver_);
  (void)add_msg->add_messenger(progress_messenger_field, progress_wnd_);
  (void)add_msg->add_pointer(cancel_field, (void*)cancel);
  (void)add_msg->set_bool(create_mode_field, create_mode_);
  (void)add_msg->set_string("bzr:archive_path", archive_path());
  if (create_mode_) {
    archive_entry_.Remove();  // Overwrite existing file if any
  }

  set_title(archive_path_.Leaf());
  log(str(s_adding), true, false, false);
  log(" ", false, false, false);
  start_thread(adder, "_adder", add_msg);
}

void MainWindow::on_add_done(Message* message) {
  // From _adder, or directly from create_folder()
  if (!message->get_bool("bzr:direct", false) && !thread_finished()) {
    return;
  }

  const int32 result = message->get_int32(result_field, bzr_done);
  if (result == bzr_cancel_archiver) {
    ask(make_alert("Error", str(s_critical_error), str(s_ok), nullptr, nullptr,
                   widgets::AlertType::stop),
        msg_answer_critical);
    return;
  }
  if (result == bzr_not_supported) {
    show_op_not_supported();
    return;
  }
  if (result != bzr_done) {
    log(str(s_loading_error), false, false, false);
    if (!archiver_->can_partially_open()) {
      return;
    }
  }

  Message added_files =
      message->find_message(file_list_field).value_or(Message());
  if (create_mode_) {
    // the archive exists now
    archive_entry_.SetTo(archive_path());
    archive_entry_.GetRef(&archive_ref_);
  }
  set_busy_state(true);
  empty_list_view_if_needed();
  archiver_->open(&archive_ref_, &added_files);
  (void)post_message(msg_add_folders_list);
}

void MainWindow::on_add_folders_list(Message* message) {
  int32 i = 0;
  if (!message->has_int32("start_index")) {
    i = 0L;
    archiver_->fill_lists(&added_file_list_, &added_dir_list_);
    if (create_mode_) {
      archiver_->get_lists(file_list_, dir_list_);
    }
  } else {
    i = message->get_int32("start_index", 0);
  }

  i = add_folders_from_list(&added_dir_list_, i);
  if (i < added_dir_list_.CountItems()) {
    (void)message->set_int32("start_index", i);
    (void)post_message(*message);
  } else {
    (void)post_message(msg_add_items_list);
  }
}

void MainWindow::on_add_items_list(Message* message) {
  int32 i = message->get_int32("start_index", 0);
  i = add_items_from_list(&added_file_list_, i);

  // Check if all items have been added
  if (i < added_file_list_.CountItems()) {
    (void)message->set_int32("start_index", i);
    (void)post_message(*message);
  } else {
    // Calculate the total size of the archive (NewGUI port: the lists hold
    // hash entries, Haiku's version read them as list entries here)
    for (int32 j = 0; j < added_file_list_.CountItems(); j++) {
      ListEntry* item =
          static_cast<HashEntry*>(added_file_list_.ItemAtFast(j))->clv_item;
      if (item != nullptr) {
        archive_size_ += item->m_length;
      }
    }

    added_file_list_.MakeEmpty();
    added_dir_list_.MakeEmpty();
    info_bar_->update_files_display(
        0L, file_list_->CountItems() + dir_list_->CountItems(), true);
    info_bar_->update_bytes_display(0L, archive_size_, true);
    set_busy_state(false);
    log(str(s_adding_done), false, false, false);
    if (create_mode_) {
      activate_ui_for_valid_archive();

      // Now update the window manager and recent file manager, now that
      // creation is over
      update_new_window();
      create_mode_ = false;
    }
  }
}

void MainWindow::on_answer_delete(Message* message) {
  if (message->get_int32(which_field, 1) == 0 && pending_delete_) {
    start_delete();
  } else {
    cancel_delete();
  }
}

void MainWindow::on_save_comment(Message* message) {
  if (archiver_ == nullptr || running_threads_ > 0) {
    return;
  }

  if (!archive_entry_.Exists()) {
    show_ark_path_error();
    return;
  }

  if (!can_write_archive()) {
    return;
  }

  // NewGUI port: the archiver writes it here at once (Haiku's version
  // showed a status window meanwhile, which could not draw while the
  // window's thread was busy)
  std::string comment(message->get_string(comment_content_field, ""));
  log(str(s_setting_comment), true, false, false);
  archiver_->set_comment(comment.data(), make_temp_directory());
}

void MainWindow::on_file_archive_info() {
  if (archiver_ == nullptr) {
    return;
  }

  auto info_wnd = std::make_unique<ArkInfoWindow>(Messenger(this), archiver_,
                                                  &archive_entry_);
  if (!info_wnd->is_valid()) {
    tell(make_alert("error", str(s_archive_missing), str(s_ok), nullptr,
                    nullptr, widgets::AlertType::stop));
    return;
  }
  info_wnd->show();
  (void)Looper::run(std::move(info_wnd));
}

void MainWindow::on_file_password() {
  if (archiver_ == nullptr) {
    return;
  }

  auto password_alert = std::make_unique<InputAlert>(
      str(s_password_request), str(s_password_prompt),
      archiver_->password().String(), true, "Cancel", "Clear", "OK",
      Messenger(this), std::make_unique<Message>(msg_answer_password));
  password_alert->show();
  (void)Looper::run(std::move(password_alert));
}

void MainWindow::on_answer_password(Message* message) {
  if (archiver_ == nullptr) {
    return;
  }

  const int32 button_index = message->get_int32(button_index_field, 0);
  if (button_index == 2L) {
    archiver_->set_password(
        std::string(message->get_string(input_text_field, "")).c_str());
  }
  if (button_index == 1L) {
    archiver_->set_password("");
  }
}

void MainWindow::on_answer_password_error(Message* message) {
  if (message->get_int32(which_field, 0) == 1L) {
    (void)post_message(msg_file_password);
  }
}

void MainWindow::on_answer_new_folder(Message* message) {
  if (message->get_int32(button_index_field, 0) == 1L) {
    create_folder(message);
  }
}

void MainWindow::on_actions_search_archive() {
  if (archiver_ == nullptr) {
    return;
  }

  if (search_wnd_.is_valid()) {
    (void)search_wnd_.send_message(msg_switch_window);
    return;
  }

  if (search_settings_msg_ == nullptr &&
      prefs_windows().find_bool_def(pf_search_wnd, false)) {
    if (auto saved = prefs_windows().find_message(pf_search_wnd_frame)) {
      search_settings_msg_ = std::make_unique<Message>(*saved);
    }
  }

  auto search_wnd = std::make_unique<SearchWindow>(
      Messenger(this), search_settings_msg_.get(), archive_path_.Leaf(),
      searchable_columns());
  search_wnd->show();
  if (auto messenger = Looper::run(std::move(search_wnd))) {
    search_wnd_ = *messenger;
  }
}

void MainWindow::on_answer_search_error() {
  if (!search_wnd_.is_valid()) {
    (void)post_message(msg_actions_search_archive);
  }
}

void MainWindow::on_edit_copy() {
  if (log_text_view_->is_focus()) {
    (void)post_message(msg_log_context_copy);
  } else {
    (void)post_message(msg_context_copy);
  }
}

void MainWindow::on_got_focus() {
  // Handle focus changed and selection
  if (list_view_->is_focus() || list_view_->scroll_view()->is_focus()) {
    update_focus_needers(list_view_->has_selection());
  } else if (log_text_view_
                 ->is_focus()) {  // Because the menu can have focus too
    update_focus_needers(true);
  }
}

void MainWindow::on_answer_save_default(Message* message) {
  if (message->get_int32(which_field, 0) == 1) {
    save_settings_as_defaults();
  }
}

void MainWindow::on_answer_save_archive(Message* message) {
  if (message->get_int32(which_field, 0) == 1 && (archiver_ != nullptr)) {
    save_settings_to_archive(nullptr);
  }
}

void MainWindow::on_save_ark_as_default() {
  if (archiver_ == nullptr) {
    return;
  }
  BString confirm_str = str(s_save_ark_as_default_confirm);
  confirm_str.ReplaceAll("%s", archiver_->archive_type());
  auto alert = make_alert(app_title, confirm_str.String(), str(s_dont_save),
                          str(s_save));
  alert->set_shortcut(0, keys::escape);
  ask(std::move(alert), msg_answer_save_ark_default);
}

void MainWindow::on_answer_save_ark_default(Message* message) {
  if (message->get_int32(which_field, 0) == 1 && (archiver_ != nullptr)) {
    archiver_->save_settings_menu();
  }
}

void MainWindow::on_save_ark_to_archive() {
  if (archiver_ == nullptr) {
    return;
  }
  BString confirm_str = str(s_save_ark_to_archive_confirm);
  confirm_str.ReplaceAll("%s", archiver_->archive_type());
  auto alert = make_alert(app_title, confirm_str.String(), str(s_dont_save),
                          str(s_save));
  alert->set_shortcut(0, keys::escape);
  ask(std::move(alert), msg_answer_save_ark_archive);
}

void MainWindow::on_answer_save_ark_archive(Message* message) {
  if (message->get_int32(which_field, 0) == 1 && (archiver_ != nullptr)) {
    save_archiver_to_archive(nullptr);
  }
}

void MainWindow::on_answer_file_delete(Message* message) {
  const int32 index = message->get_int32(which_field, 0);
  if (index == 2)  // Trash archive (NewGUI port: the desktop's trash)
  {
    if (!move_to_trash(archive_path())) {
      return;
    }
  } else if (index == 1) {  // Delete archive
    archive_entry_.Remove();
  } else {  // Cancel
    return;
  }

  (void)post_message(msg_file_close);
}

// --- Interface Functions ---

void MainWindow::add_tool_bar() {
  const gfx::Rect button_rect{0, 0, toolbar_width + 8, 0};
  const gfx::Color back_color = toolbar_back_color;
  BitmapPool* bmps = BitmapPool::current();

  // Construct the toolbar buttons
  auto new_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:New", str(s_toolbar_new), bmps->tbar_new_bmp,
      nullptr, std::make_unique<Message>(msg_file_new), false, back_color,
      below_icon);
  new_button->set_tool_tip(str(s_toolbar_new_bh));

  auto open_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:Open", str(s_toolbar_open), bmps->tbar_open_bmp,
      nullptr, std::make_unique<Message>(msg_file_open), true, back_color,
      below_icon);
  open_button->set_tool_tip(str(s_toolbar_open_bh));

  auto search_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:Search", str(s_toolbar_search),
      bmps->tbar_search_bmp, bmps->tbar_search_disabled_bmp,
      std::make_unique<Message>(msg_actions_search_archive), false, back_color,
      below_icon);
  search_button->set_tool_tip(str(s_toolbar_search_bh));

  auto extract_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:Extract", str(s_toolbar_extract),
      bmps->tbar_extract_bmp, bmps->tbar_extract_disabled_bmp,
      std::make_unique<Message>(msg_actions_extract), true, back_color,
      below_icon);
  extract_button->set_enabled(false);
  extract_button->set_tool_tip(str(s_toolbar_extract_bh));

  auto view_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:View", str(s_toolbar_view), bmps->tbar_view_bmp,
      bmps->tbar_view_disabled_bmp, std::make_unique<Message>(msg_actions_view),
      false, back_color, below_icon);
  view_button->set_enabled(false);
  view_button->set_tool_tip(str(s_toolbar_view_bh));

  auto add_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:Add", str(s_toolbar_add), bmps->tbar_add_bmp,
      bmps->tbar_add_disabled_bmp, std::make_unique<Message>(msg_actions_add),
      false, back_color, below_icon);
  add_button->set_enabled(false);
  add_button->set_tool_tip(str(s_toolbar_add_bh));

  auto delete_button = std::make_unique<ImageButton>(
      button_rect, "MainWindow:Delete", str(s_toolbar_delete),
      bmps->tbar_delete_bmp, bmps->tbar_delete_disabled_bmp,
      std::make_unique<Message>(msg_actions_delete), false, back_color,
      below_icon);
  delete_button->set_enabled(false);
  delete_button->set_tool_tip(str(s_toolbar_delete_bh));

  // Construct the toolbar object (NewGUI port: its place comes from the
  // window's layout, its height stays the one of Haiku's version)
  float btn_width = 0.0F;
  float btn_height = 0.0F;
  new_button->get_preferred_size(&btn_width, &btn_height);
  tool_bar_height_ = btn_height + 2 * ToolBar::mk_border + 2;
  tool_bar_ = new ToolBar(gfx::Rect{0, 0, bounds().width(), tool_bar_height_},
                          "MainWindow:ToolBar", back_color);
  tool_bar_->set_explicit_min_size({layout::size_unset, tool_bar_height_});
  tool_bar_->set_explicit_max_size({layout::size_unlimited, tool_bar_height_});
  tool_bar_->set_explicit_preferred_size(
      {layout::size_unset, tool_bar_height_});

  // Add toolbar buttons to the toolbar object (NewGUI port: they take their
  // size here, Haiku's took it when attached, as the toolbar was in the window
  // before them)
  for (ImageButton* button :
       {new_button.get(), open_button.get(), search_button.get(),
        extract_button.get(), view_button.get(), add_button.get(),
        delete_button.get()}) {
    button->resize_to_preferred();
  }
  new_button_ = tool_bar_->add_item(std::move(new_button));
  open_button_ = tool_bar_->add_item(std::move(open_button));
  tool_bar_->add_separator_item();
  search_button_ = tool_bar_->add_item(std::move(search_button));
  extract_button_ = tool_bar_->add_item(std::move(extract_button));
  view_button_ = tool_bar_->add_item(std::move(view_button));
  add_button_ = tool_bar_->add_item(std::move(add_button));
  delete_button_ = tool_bar_->add_item(std::move(delete_button));
  tool_bar_->add_separator_item(true);
}

void MainWindow::add_info_bar() {
  info_bar_height_ = infobar_height + 1;
  info_bar_ = new InfoBar(gfx::Rect{0, 0, bounds().width(), info_bar_height_},
                          "MainWindow:InfoBar", toolbar_back_color);
  info_bar_->set_explicit_min_size({layout::size_unset, info_bar_height_});
  info_bar_->set_explicit_max_size({layout::size_unlimited, info_bar_height_});
  info_bar_->set_explicit_preferred_size(
      {layout::size_unset, info_bar_height_});
}

void MainWindow::add_list_view() {
  // The list of the archive's entries with its columns (NewGUI port: NewGUI's
  // BColumnListView, which has the scroll bars and the expanders itself)
  list_view_ = new BeezerListView("MainWindow:ListView");
  list_view_->add_columns();
  list_view_->set_explicit_min_size(
      {list_view_->column_for(field_name)->width() + 36.0F + 14 + 8, 80});
  update_list_view();
}

void MainWindow::add_log_text_view() {
  // Setup the output text view's background (parent) view (the split view takes
  // it)
  const gfx::Rect frame{0, 0, 400, 150};
  output_back_view_ = new BevelView(frame, "MainWindow:OutputBackView",
                                    bt_outset, follow_all, ViewFlag::will_draw);
  output_back_view_->set_view_color(background_color);
  output_back_view_->set_explicit_min_size({layout::size_unset, 40});

  // Create an inset view just for looks
  auto inset_view = std::make_unique<BevelView>(
      frame.inset_by_copy(ui_margin, ui_margin), "MainWindow:InnerLogBackView",
      bt_inset, follow_all, ViewFlag::will_draw);
  const float edge = inset_view->edge_thickness();
  const gfx::Rect inset_bounds = inset_view->bounds();

  // Setup the LogTextView with scrolling
  auto log_text_view = std::make_unique<LogTextView>(
      gfx::Rect{0, 0, 100, 100}, "MainWindow:LogTextView", follow_all,
      ViewFlag::will_draw);
  log_text_view_ = log_text_view.get();
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "MainWindow:LogScrollView", std::move(log_text_view), follow_all,
      ViewFlag::will_draw, false, true, BorderStyle::none);
  scroll_view->move_to({edge, edge});
  scroll_view->resize_to(inset_bounds.width() - (2 * edge),
                         inset_bounds.height() - (2 * edge));
  inset_view->add_child(std::move(scroll_view));
  output_back_view_->add_child(std::move(inset_view));
}

void MainWindow::toggle_column(int32 field) {
  // Toggle the column & menu item
  widgets::Column* column = list_view_->column_for(field);
  if (column == nullptr) {
    return;
  }

  column->set_visible(!column->is_visible());
  if (widgets::MenuItem* item = main_menu_->columns_sub_menu->item_at(field)) {
    item->set_marked(column->is_visible());
  }
}

void MainWindow::toggle_tool_bar() {
  main_menu_->settings_menu->find_item(msg_toggle_toolbar)
      ->set_marked(!(tool_bar_->is_shown()));
  tool_bar_->toggle();
}

void MainWindow::toggle_info_bar() {
  main_menu_->settings_menu->find_item(msg_toggle_infobar)
      ->set_marked(!(info_bar_->is_shown()));
  info_bar_->toggle();
}

void MainWindow::bar_toggled(Message* message) {
  // NewGUI port: the bar resized itself, the layout keeps it so (Haiku's
  // version moved and resized the views below it)
  const bool is_hidden = message->get_bool(hidden_field, false);
  const float bar_height = message->get_float(bar_height_field, 0);
  View* bar = message->what == msg_toolbar_toggled ? (View*)tool_bar_
                                                   : (View*)info_bar_;
  const float full_height = message->what == msg_toolbar_toggled
                                ? tool_bar_height_
                                : info_bar_height_;
  const float height = is_hidden ? full_height - bar_height : full_height;
  bar->set_explicit_min_size({layout::size_unset, height});
  bar->set_explicit_max_size({layout::size_unlimited, height});
  bar->set_explicit_preferred_size({layout::size_unset, height});

  if (message->what == msg_toolbar_toggled) {
    main_menu_->settings_menu->find_item(msg_toggle_toolbar)
        ->set_marked(!is_hidden);
  } else {
    main_menu_->settings_menu->find_item(msg_toggle_infobar)
        ->set_marked(!is_hidden);
  }
}

void MainWindow::toggle_action_log() {
  // Toggle the activity log (NewGUI port: by collapsing it in the split view)
  log_hidden_ = !log_hidden_;
  split_view_->set_item_collapsed(1, log_hidden_);
  main_menu_->settings_menu->find_item(msg_toggle_log)
      ->set_marked(!log_hidden_);
}

void MainWindow::adjust_columns() {
  // Hide columns that the archiver doesn't have info about (NewGUI port: the
  // archiver returns their fields in place of Haiku's column pointers)
  for (const int32 field : archiver_->hidden_columns()) {
    widgets::Column* column = list_view_->column_for(field);
    if (column != nullptr && column->is_visible()) {
      toggle_column(field);
    }
  }
}

std::vector<std::pair<int32, std::string>> MainWindow::searchable_columns()
    const {
  // The columns the archiver has information for, by their fields (NewGUI port:
  // Haiku's search window got the column pointers and asked the archiver
  // itself)
  const std::vector<int32> hidden = archiver_->hidden_columns();

  std::vector<std::pair<int32, std::string>> columns;
  for (int32 field = field_name; field <= field_crc; field++) {
    if (std::ranges::find(hidden, field) != hidden.end()) {
      continue;
    }
    std::string title;
    list_view_->column_for(field)->get_column_name(&title);
    columns.emplace_back(field, title);
  }
  return columns;
}

void MainWindow::search(Message* message) {
  // Cache the search settings so we can pass it to the SearchWindow the next
  // time
  search_settings_msg_ = std::make_unique<Message>(*message);
  search_settings_msg_->what = msg_search_closed;

  // Add logtext view descriptive text
  BString search_text = str(s_searching_for);
  search_text << " ";
  search_text.ReplaceFirst(
      "%s", std::string(message->get_string(expr_field, "")).c_str());
  log(search_text.String(), true, true, false);

  std::string error_string;
  const int32 found_count = list_view_->search(message, error_string);

  // Add logtext number of entries
  if (found_count >= 0) {
    BString number_of_entries;
    if (found_count == 1) {
      number_of_entries = str(s_searching_entry);
    } else {
      number_of_entries = str(s_searching_entries);
      number_of_entries << " ";
      BString count;
      count << found_count;
      number_of_entries.ReplaceFirst("%d", count.String());
    }
    log(number_of_entries.String(), false, false, false);
  }
  log(str(s_searching_done), false, false, false);

  if (found_count == -1) {
    // The search window comes back after the alert when it closed after the
    // search
    BString error_str = str(s_error_in_regexp);
    error_str << "\n\n'" << error_string.c_str() << "'";
    ask(make_alert("Error", error_str.String(), str(s_ok), nullptr, nullptr,
                   widgets::AlertType::stop),
        msg_answer_search_error);
  }
}

// --- Update Functions ---

void MainWindow::update_list_view() {
  const gfx::Color act_fore =
      prefs_interface().find_color_def(pf_act_fore, active_fore_color);
  const gfx::Color act_back =
      prefs_interface().find_color_def(pf_act_back, active_select_color);
  list_view_->set_color(widgets::ColumnListViewColor::selection_text, act_fore);
  list_view_->set_color(widgets::ColumnListViewColor::selection, act_back);
  list_view_->set_color(widgets::ColumnListViewColor::non_focus_selection,
                        act_back);
}

void MainWindow::update_file_select_needers(bool enable) {
  // Items that should be enabled when file items are selected, disabled
  // otherwise
  view_button_->set_enabled(enable);
  main_menu_->actions_menu->find_item(msg_actions_view)->set_enabled(enable);
  main_menu_->actions_menu->find_item(msg_actions_open_with)
      ->set_enabled(enable);
}

void MainWindow::update_focus_needers(bool enable) {
  // When listview has focus- enable/disable according to selection - otherwise
  // enable
  main_menu_->edit_menu->find_item(msg_edit_copy)->set_enabled(enable);
}

void MainWindow::update_select_needers(bool enable) {
  // Items that should be enabled when any item is selected, disabled when no
  // selection
  main_menu_->actions_menu->find_item(str(s_extract_selected))
      ->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_copy)->set_enabled(enable);
  main_menu_->actions_menu->find_item(msg_actions_delete)->set_enabled(enable);
  delete_button_->set_enabled(enable);
}

void MainWindow::update_list_item_needers(bool enable) {
  // Items that should be disabled when no items are there in the list, enabled
  // otherwise
  main_menu_->edit_menu->find_item(msg_edit_expand_selected)
      ->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_collapse_selected)
      ->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_expand_all)->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_collapse_all)->set_enabled(enable);
  main_menu_->edit_menu->find_item(str(s_select_all))->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_deselect_all)->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_invert_selection)
      ->set_enabled(enable);
}

void MainWindow::update_folder_select_needers(bool enable) {
  // Items that should enabled when folder items are selected, disabled
  // otherwise
  main_menu_->edit_menu->find_item(msg_edit_expand_selected)
      ->set_enabled(enable);
  main_menu_->edit_menu->find_item(msg_edit_collapse_selected)
      ->set_enabled(enable);
}

void MainWindow::update_valid_archive_needers(bool enable) {
  // Here the commands that need a valid archive like "Extract" commands etc.
  // are disabled/enabled
  add_button_->set_enabled(enable);
  extract_button_->set_enabled(enable);
  search_button_->set_enabled(enable);
  main_menu_->actions_menu->find_item(msg_actions_search_archive)
      ->set_enabled(enable);
  main_menu_->actions_menu->find_item(msg_actions_extract)->set_enabled(enable);
  main_menu_->actions_menu->find_item(str(s_extract_to))->set_enabled(enable);
  if (enable) {
    main_menu_->actions_menu->find_item(str(s_extract_selected))
        ->set_enabled(list_view_->has_selection());
  } else {
    main_menu_->actions_menu->find_item(str(s_extract_selected))
        ->set_enabled(false);
  }

  // Comments-alone we will handle it differently - first the format must
  // support comments,
  widgets::MenuItem* item =
      main_menu_->actions_menu->find_item(msg_actions_comment);
  if ((item != nullptr) && !bad_archive_) {
    item->set_enabled(enable);
  }

  // We handle archive passwords differently
  item = main_menu_->file_menu->find_item(msg_file_password);
  if (item != nullptr) {
    item->set_enabled(enable);
  }

  main_menu_->actions_menu->find_item(msg_actions_test)->set_enabled(enable);
  main_menu_->file_menu->find_item(msg_file_delete)->set_enabled(enable);
  main_menu_->file_menu->find_item(msg_file_archive_info)->set_enabled(enable);
  if (bad_archive_) {
    enable = false;
  }

  main_menu_->actions_menu->find_item(msg_actions_add)->set_enabled(enable);
  main_menu_->actions_menu->find_item(msg_actions_create_folder)
      ->set_enabled(enable);
}

void MainWindow::update_info_bar(int32 count, int64 bytes) const {
  // The below "false" indicate NOT to change the total count/bytes
  info_bar_->update_files_display(count, 0, false);
  info_bar_->update_bytes_display(bytes, 0, false);
}

void MainWindow::update_ui_as_per_selection() {
  bool enable = false;
  bool all_dirs = true;
  bool at_least_one_selection = false;
  for (ListEntry* item : list_view_->selection()) {
    at_least_one_selection = true;
    if (!item->is_super_item()) {
      enable = true;
      all_dirs = false;
      break;
    }
  }

  update_file_select_needers(enable);

  // Because we have allDirs initially to true we need to check for no selection
  // case
  update_select_needers(at_least_one_selection);
  if (at_least_one_selection) {
    update_folder_select_needers(all_dirs);
  } else {
    update_folder_select_needers(false);
  }
}

void MainWindow::update_window_manager(bool is_closing) {
  if (is_closing) {
    window_mgr_->remove_window(Messenger(this));
  } else {
    window_mgr_->set_title(Messenger(this), title());
    update_windows_menu();
    window_mgr_->update_from(Messenger(this), false);
  }
}

void MainWindow::activate_ui_for_valid_archive() {
  // Bad archive may mean corrupted or a non-archive acting like an archive, we
  // can't differentiate as both come from err stream, so give benefit of doubt
  // and enable things as tho valid archive
  update_valid_archive_needers(true);
  if (file_list_->CountItems() > 0L || dir_list_->CountItems() > 0L) {
    update_list_item_needers(true);
  }

  // Allow context-menu to be invoked from this point on, its safe now as
  // loading is complete
  list_view_->set_context_menu(main_menu_->archive_context_menu.get());
}

void MainWindow::update_new_window() {
  recent_mgr_->add_path(archive_path());
  window_mgr_->update_from(Messenger(this), Message(msg_update_recent), true);
  update_recent_menu();
  update_extract_menu();
  update_window_manager();
}

void MainWindow::update_recent_menu() {
  main_menu_->set_recent_menu(
      recent_mgr_->build_menu(str(s_open), "refs", app_messenger()));
  open_button_->set_context_menu(
      recent_mgr_->build_pop_up_menu(nullptr, "refs", app_messenger()));
}

void MainWindow::update_extract_menu() {
  // NewGUI port: the items have the path and whether they extract all files in
  // their messages (Haiku's version read the item's label and its menu), so
  // "Extract to" and "Extract selected" get a menu each
  auto build = [this](widgets::Menu* menu, bool all_files) {
    for (int32 i = 0; i < menu->count_items(); i++) {
      if (Message* message = menu->item_at(i)->message()) {
        (void)message->set_bool(all_files_field, all_files);
      }
    }
    add_favorite_extract_paths(menu, all_files);
    add_dynamic_extract_paths(menu, all_files);
    menu->set_target_for_items(Messenger(this));
  };

  const Messenger self(this);
  std::unique_ptr<widgets::Menu> extract_to =
      extract_mgr_->build_menu(str(s_extract_to), path_field, self);
  std::unique_ptr<widgets::Menu> extract_selected =
      extract_mgr_->build_menu(str(s_extract_selected), path_field, self);
  build(extract_to.get(), true);
  build(extract_selected.get(), false);
  main_menu_->set_extract_paths_menus(std::move(extract_to),
                                      std::move(extract_selected));

  std::unique_ptr<widgets::PopUpMenu> popup_menu =
      extract_mgr_->build_pop_up_menu(nullptr, path_field, self);
  build(popup_menu.get(), true);
  extract_button_->set_context_menu(std::move(popup_menu));
}

void MainWindow::update_windows_menu() {
  // Need to reconstruct the window list as something changed - new/close/title
  // change happened (NewGUI port: each item goes to its window, which activates
  // itself)
  widgets::Menu* wnd_menu = main_menu_->windows_menu;
  (void)wnd_menu->remove_items(0L, wnd_menu->count_items());
  std::vector<WindowMgr::Window> windows = window_mgr_->windows();
  const Messenger self(this);
  for (size_t i = 0; i < windows.size(); i++) {
    auto menu_item = std::make_unique<widgets::MenuItem>(
        windows[i].title, std::make_unique<Message>(msg_switch_window),
        i < 10 ? (char)('0' + i) : 0);
    menu_item->set_target(windows[i].messenger);
    if (windows[i].messenger == self) {
      menu_item->set_marked(true);
    }
    (void)wnd_menu->add_item(std::move(menu_item));
  }
}

void MainWindow::set_busy_state(bool on) const {
  // Note - the BarberPole() will NOT adjust pulse when it stops animating
  // as we will be passing false to the "adjustPulse" parameter
  info_bar_->load_indicator()->set_value(on, on);
}

// --- Delete Functions ----

void MainWindow::clear_delete_lists() {
  delete_file_list_.clear();
  delete_dir_list_.clear();
  pending_delete_.reset();
}

int32 MainWindow::add_file_to_delete(ListEntry* sel_entry, Message* message,
                                     BList* file_list) {
  // Don't add file entries if the folder entry has been added (SELECTED)
  // but add files that are at the root i.e. no parent folder (BUG-FIX)
  ListEntry* super_item = list_view_->superitem(sel_entry);
  if (super_item == nullptr || !super_item->is_selected()) {
    BString buf = sel_entry->full_path.String();
    buf.ReplaceAll("*", "\\*");
    (void)message->add_string(path_field, buf.String());
  }

  file_list->AddItem(sel_entry);
  return 1;
}

int32 MainWindow::add_folder_to_delete(ListEntry* sel_entry, Message* message,
                                       BList* file_list, BList* dir_list,
                                       std::vector<ListEntry*>* hack_entries) {
  int32 count = 0;
  // For add-ons that SupportFolderEntity() == false (like zip) if we simply
  // pass the folder name it won't delete files inside it, we need to pass
  // folder/* but before this we need to escape * with \\* from the path
  if (!archiver_->supports_folder_entity()) {
    // escape the * of the name, then append the real wildcard
    BString buf = sel_entry->full_path.String();
    buf.ReplaceAll("*", "\\*");
    buf << '/' << '*';
    (void)message->add_string(path_field, buf.String());

    // If a folder is collapsed and selected add all its subitems to our
    // message, else select its subitems this is critical as we rely on
    // selection (see delete_files_from_archive())
    if (!sel_entry->is_expanded()) {
      count += add_folder_to_message(sel_entry, message, false, file_list,
                                     dir_list, true);
    } else {
      // alter selection so items under this dir are included in the walk
      list_view_->select_sub_items(sel_entry);
    }
    dir_list->AddItem(sel_entry);
    count++;
  } else {
    if (sel_entry->is_expanded()) {
      hack_entries->push_back(sel_entry);
    }

    count += archiver_->table()->find_under(message, path_field,
                                            sel_entry->full_path.String(),
                                            file_list, dir_list);
    // Don't select any sub-items here as what happens is (since this main
    // loop loops selected items we re-add items that are selected, so don't
    // change selection here)
  }
  return count;
}

void MainWindow::delete_files_from_archive() {
  if (archiver_ == nullptr || running_threads_ > 0) {
    return;
  }

  // Check if archive is NOT readonly
  if (!can_write_archive()) {
    return;
  }

  // 0.06: Check if the archiver supports deleting of files
  if (!archiver_->can_delete_files()) {
    show_op_not_supported();
    return;
  }

  // Setup deletion process (NewGUI port: without the status window of Haiku's
  // version, as the window's thread is busy gathering anyway)
  clear_delete_lists();
  auto msg = std::make_unique<Message>(msg_actions_delete);
  list_view_->send_selection_message(false);
  public_thread_cancel_ = false;  // Reset this

  BList file_list;
  BList dir_list;
  std::vector<ListEntry*> hack_entry_list;
  int32 count = 0L;

  // The selection is walked as it grows: expanded folders get their entries
  // selected along, which are visible rows after them
  for (ListEntry* sel_entry : list_view_->visible_entries()) {
    if (!sel_entry->is_selected()) {
      continue;
    }
    if (sel_entry->is_super_item()) {
      count += add_folder_to_delete(sel_entry, msg.get(), &file_list, &dir_list,
                                    &hack_entry_list);
    } else {
      count += add_file_to_delete(sel_entry, msg.get(), &file_list);
    }
  }

  // Change selection if needed (for hackentries)
  for (ListEntry* hack_entry : hack_entry_list) {
    list_view_->select_sub_items(hack_entry);
  }

  for (int32 i = 0; i < file_list.CountItems(); i++) {
    delete_file_list_.push_back(
        static_cast<ListEntry*>(file_list.ItemAtFast(i)));
  }
  for (int32 i = 0; i < dir_list.CountItems(); i++) {
    delete_dir_list_.push_back(static_cast<ListEntry*>(dir_list.ItemAtFast(i)));
  }

  if (count == 0L) {
    cancel_delete();
    return;
  }

  (void)msg->add_int32(count_field, count);
  (void)msg->add_string(preparing_field, str(s_preparing_for_delete));
  (void)msg->add_string(progress_action_field, str(s_deleting));
  pending_delete_ = std::move(msg);

  // Don't update infobar - as it will result in recount of items, bytes which
  // will further slow down the process while deleting LARGE number of files
  // (like BeBookmarks.zip) Ask confirmation!!
  auto warn_alert =
      make_alert("Warning", str(s_delete_warning), str(s_yes_delete),
                 str(s_no_dont_delete), nullptr, widgets::AlertType::warning);
  warn_alert->set_shortcut(1L, keys::escape);
  ask(std::move(warn_alert), msg_answer_delete);
}

void MainWindow::start_delete() {
  // Proceed to remove files
  const std::unique_ptr<Message> msg = std::move(pending_delete_);
  volatile bool* cancel = nullptr;
  auto progress_wnd =
      std::make_unique<ProgressWindow>(Messenger(this), msg.get(), cancel);
  progress_wnd->show();
  if (auto messenger = Looper::run(std::move(progress_wnd))) {
    progress_wnd_ = *messenger;
  }

  auto* thread_args = new Message('inf_');
  (void)thread_args->add_messenger(progress_messenger_field, progress_wnd_);
  (void)thread_args->add_pointer(archiver_ptr_field, (void*)archiver_);
  (void)thread_args->add_pointer(cancel_field, (void*)cancel);
  (void)thread_args->add_message(file_list_field, *msg);

  log(str(s_deleting), true, false, false);
  start_thread(deletor, "_deletor", thread_args);
}

void MainWindow::cancel_delete() {
  clear_delete_lists();
  list_view_->send_selection_message(true);
  list_view_->selection_changed();
}

void MainWindow::delete_done(Message* message) {
  const status_t result = message->get_int32(result_field, B_ERROR);
  switch (result) {
    case bzr_cancel_archiver: {
      // Canceling a delete is painful
      clear_delete_lists();
      ask(make_alert("Error", str(s_critical_error), str(s_ok), nullptr,
                     nullptr, widgets::AlertType::stop),
          msg_answer_critical);
      break;
    }

    case bzr_done:
    case bzr_errstream_found: {
      if (result == bzr_done) {
        log(str(s_deleting_done), false, false, false);
        delete_update();
      } else {
        log(str(s_deleting_error), false, false, false);
        cancel_delete();
      }
      break;
    }

    case bzr_archive_path_init_error:
      show_ark_path_error();
      cancel_delete();
      break;

    default:
      cancel_delete();
      break;
  }
}

void MainWindow::remove_entry(ListEntry* entry, size_t& bytes_removed) {
  // NewGUI port: a row leaves the list with its subrows, so the entries below
  // it leave the archiver's table and lists as well (they are deleted with it)
  (void)bytes_removed;
  for (ListEntry* sub_item : list_view_->sub_items(entry, true)) {
    HashEntry* hash_entry =
        archiver_->table()->find(sub_item->full_path.String());
    if (hash_entry != nullptr && hash_entry->clv_item == sub_item) {
      (void)(sub_item->is_super_item() ? dir_list_ : file_list_)
          ->RemoveItem(hash_entry);
      archiver_->table()->remove(hash_entry);
    }
  }

  const std::unique_ptr<widgets::Row> removed = list_view_->remove_row(entry);
}

void MainWindow::delete_update() {
  // Update all hash items, list view of the deleted items
  size_t bytes_removed = 0;
  list_view_->send_selection_message(false);
  std::set<ListEntry*> doomed;

  // Delete file items by looking it up from the hashtable
  for (ListEntry* sel_entry : delete_file_list_) {
    const BString path = sel_entry->full_path;

    // We put this in a while loop so that archivers like tar delete all
    // occurrences of the file if there are duplicate files
    HashEntry* entry(nullptr);
    while ((entry = archiver_->table()->find(path.String())) != nullptr) {
      if (entry->clv_item != nullptr && doomed.insert(entry->clv_item).second) {
        bytes_removed += static_cast<size_t>(entry->clv_item->m_length);
      }
      file_list_->RemoveItem(entry);
      archiver_->table()->remove(entry);

      // No need to waste time Find()ing selEntry again if the archiver has only
      // unique files
      if (archiver_->can_replace_files()) {
        break;
      }
    }
  }

  // Delete folder items -- we look-up the hashtable and find the CLVItem we
  // need from the list of HashTable folder items
  for (ListEntry* sel_entry : delete_dir_list_) {
    HashEntry* entry = archiver_->table()->find(sel_entry->full_path.String());
    if (entry != nullptr) {
      bytes_removed += static_cast<size_t>(sel_entry->m_length);
      dir_list_->RemoveItem(entry);
      archiver_->table()->remove(entry);  // Bug fixed
      doomed.insert(sel_entry);
    }
  }

  // Remove the rows from the list: only those whose folder stays, the others go
  // with it; they are all found before the first goes
  std::vector<ListEntry*> top_entries;
  for (ListEntry* entry : doomed) {
    bool folder_goes = false;
    for (ListEntry* parent = list_view_->superitem(entry); parent != nullptr;
         parent = list_view_->superitem(parent)) {
      if (doomed.contains(parent)) {
        folder_goes = true;
        break;
      }
    }
    if (!folder_goes) {
      top_entries.push_back(entry);
    }
  }
  for (ListEntry* entry : top_entries) {
    remove_entry(entry, bytes_removed);
  }

  // Update archive size, displays
  archive_size_ -= static_cast<off_t>(bytes_removed);
  info_bar_->update_files_display(
      0L, file_list_->CountItems() + dir_list_->CountItems(), true);
  info_bar_->update_bytes_display(0L, archive_size_, true);
  list_view_->send_selection_message(true);
  list_view_->selection_changed();
  clear_delete_lists();
}

// --- Test Functions ---

void MainWindow::test_archive() {
  if (archiver_ == nullptr || running_threads_ > 0) {
    return;
  }

  // Setup test process
  Message msg(msg_actions_test);
  volatile bool* cancel = nullptr;
  (void)msg.add_int32(count_field, file_list_->CountItems());
  (void)msg.add_string(preparing_field, str(s_preparing_for_test));
  (void)msg.add_string(progress_action_field, str(s_testing_archive));
  auto progress_wnd =
      std::make_unique<ProgressWindow>(Messenger(this), &msg, cancel);
  progress_wnd->show();
  if (auto messenger = Looper::run(std::move(progress_wnd))) {
    progress_wnd_ = *messenger;
  }

  auto* thread_args = new Message('inf_');
  (void)thread_args->add_messenger(progress_messenger_field, progress_wnd_);
  (void)thread_args->add_pointer(archiver_ptr_field, (void*)archiver_);
  (void)thread_args->add_pointer(cancel_field, (void*)cancel);

  log(str(s_testing_archive));
  start_thread(tester, "_tester", thread_args);
}

void MainWindow::test_done(Message* message) {
  const status_t result = message->get_int32(result_field, B_ERROR);
  switch (result) {
    case bzr_cancel_archiver:
      log(str(s_testing_canceled), false, false, false);
      break;

    case bzr_done:
    case bzr_errstream_found: {
      log(result == bzr_done ? str(s_testing_done) : str(s_testing_error),
          false, false, false);
      if (message->has_string(text_field)) {
        std::unique_ptr<widgets::Alert> err_alert;
        if (result == bzr_errstream_found) {
          err_alert = make_alert("Error", str(s_testing_errorwarning),
                                 str(s_view_error), str(s_cancel), nullptr,
                                 widgets::AlertType::stop);
        } else {
          err_alert = make_alert("Result", str(s_testing_noerrorfound),
                                 str(s_view_error), str(s_ok), nullptr,
                                 widgets::AlertType::info);
        }

        err_alert->set_shortcut(1L, keys::escape);
        ask(std::move(err_alert), msg_answer_test, message);
      }
      break;
    }

    case bzr_archive_path_init_error:
      show_ark_path_error();
      break;

    case bzr_not_supported:
      show_op_not_supported();
      break;
    default:
      break;
  }
}

// --- Extract Functions ---

void MainWindow::extract_done(Message* message) {
  const status_t result = message->get_int32(result_field, B_ERROR);
  const BString dir_path = string_at(*message, paths_field, 0);
  switch (result) {
    case bzr_cancel_archiver: {
      log(str(s_extraction_canceled), true, true, true);
      if (prefs_extract().find_bool_def(pf_open, true)) {
        open_folder(dir_path.String());
      }
      break;
    }

    case bzr_password_error: {
      log(str(s_password_error), true, true, true);
      if (!message->has_bool(fail_on_null_field)) {
        ask(make_alert("Error", str(s_password_error_desc), str(s_cancel),
                       str(s_password_set), nullptr, widgets::AlertType::stop),
            msg_answer_password_error);
      }
      break;
    }

    case bzr_done: {
      log(str(s_extracting_done), true, true, true);
      if (prefs_extract().find_bool_def(pf_open, true)) {
        open_folder(dir_path.String());
      }

      if (prefs_extract().find_bool_def(pf_quit, false)) {
        (void)post_message(msg_file_quit);
      } else if (prefs_extract().find_bool_def(pf_close, false)) {
        (void)post_message(msg_file_close);
      }
      break;
    }

    case bzr_extract_dir_init_error: {
      log(str(s_extract_dir_error), true, true, true);
      break;
    }

    case bzr_archive_path_init_error: {
      show_ark_path_error();
      break;
    }

    default: {
      log(str(s_unknown_error), true, true, true);
      break;
    }
  }
}

void MainWindow::extract_archive(const char* dir_path, bool full_archive) {
  if (archiver_ == nullptr || running_threads_ > 0) {
    return;
  }

  // Setup extraction process (NewGUI port: the window does not close while the
  // thread runs, which Haiku's version ensured with m_criticalSection for "Quit
  // after extract")
  public_thread_cancel_ =
      false;  // Reset this in case some previous public thread was canceled
              // as it will be checked in add_folder_to_message()
  Message msg(full_archive ? msg_extract_to : msg_extract_selected_to);
  (void)msg.add_string(paths_field, dir_path);

  // Don't include folder to the items to be extracted simply because archivers
  // won't include a progress-bar update for folder entries
  if (full_archive) {
    (void)msg.add_int32(count_field, file_list_->CountItems());
  } else {
    int32 file_count = 0L;
    for (ListEntry* sel_entry : list_view_->visible_entries()) {
      if (!sel_entry->is_selected()) {
        continue;
      }
      if (!sel_entry->is_super_item())  // File - no problems just add it!
      {
        (void)msg.add_string(path_field, sel_entry->full_path.String());
        file_count++;
      } else {
        // If a folder is collapsed and selected add all its subitems to our
        // message
        if (!sel_entry->is_expanded()) {  // Count only file entries not folder
                                          // entries
          file_count += add_folder_to_message(sel_entry, &msg, true);
        } else {
          // For expanded+selected folders just select all its sub-items
          // This is because for add-ons that DOES support folder entry instead
          // of JUST extract that ONE dir (without contents) it would actually
          // extract WITH the contents So what we do is: Whether the add-on
          // supports folders or NOT we always extract the contents of a
          // expanded+selected folder by selecting its subitems
          list_view_->select_sub_items(sel_entry);
        }
      }
    }

    // fileCount shouldn't be zero due to disabling/enabling of the menuitem
    (void)msg.add_int32(count_field, file_count);
  }

  (void)msg.add_string(preparing_field, str(s_preparing_for_extract));
  (void)msg.add_string(progress_action_field, str(s_extracting));

  volatile bool* cancel = nullptr;
  auto progress_wnd =
      std::make_unique<ProgressWindow>(Messenger(this), &msg, cancel);
  progress_wnd->show();
  if (auto messenger = Looper::run(std::move(progress_wnd))) {
    progress_wnd_ = *messenger;
  }

  auto* thread_args = new Message('inf_');
  (void)thread_args->add_string(paths_field, dir_path);
  (void)thread_args->add_messenger(progress_messenger_field, progress_wnd_);
  (void)thread_args->add_pointer(archiver_ptr_field, (void*)archiver_);
  (void)thread_args->add_bool(all_files_field, full_archive);
  (void)thread_args->add_pointer(cancel_field, (void*)cancel);
  if (!full_archive) {
    (void)thread_args->add_message(file_list_field, msg);
  }

  log(str(s_extracting_to));
  log(dir_path, false, false, false);
  start_thread(extractor, "_extractor", thread_args);
}

bool MainWindow::is_extract_path_valid(const char* path,
                                       bool throw_alert_error_if_any) {
  BEntry dir_entry(path, true);
  if (!dir_entry.Exists()) {
    create_directory(path, 0777);
    dir_entry.SetTo(path, true);
  }

  if (!dir_entry.IsDirectory()) {
    if (throw_alert_error_if_any) {
      auto err_alert =
          make_alert("error", str(s_folder_creation_failed), str(s_ok));
      err_alert->set_shortcut(0L, keys::escape);
      tell(std::move(err_alert));
    }

    return false;
  }

  return true;
}

void MainWindow::show_extract_panel(uint32 what) {
  // NewGUI port: the system's dialog for folders; Haiku's panel had a button
  // for the current folder
  if (extract_to_panel_ == nullptr) {
    extract_to_panel_ = std::make_unique<SelectDirPanel>(
        Messenger(this), std::string_view(),
        std::make_unique<Message>(msg_extract_to));
    extract_to_panel_->set_button_label(
        widgets::FilePanelButton::default_button, str(s_extract_select_button));
  }

  // Set the title for the FilePanel
  BString title_str = what == msg_actions_extract_to
                          ? str(s_select_extract_to_path)
                          : str(s_select_extract_selected_to_path);
  title_str << title().c_str() << ":";
  extract_to_panel_->set_title(title_str.String());

  // Reset the message of the FilePanel
  extract_to_panel_->set_message(std::make_unique<Message>(
      what == msg_actions_extract_to ? msg_extract_to
                                     : msg_extract_selected_to));
  (void)extract_to_panel_->show();
}

// --- Open Functions ---

int32 MainWindow::add_folder_to_message(ListEntry* item, Message* message,
                                        bool count_only_files, BList* file_list,
                                        BList* dir_list, bool skip_files) {
  // The following code gets all subitems of an item both for
  // expanded/unexpanded items
  int32 count = 0L;
  int32 folder_count = 0L;
  for (ListEntry* sub_item : list_view_->sub_items(item, true)) {
    if (public_thread_cancel_) {
      break;
    }

    count++;
    if (!sub_item->is_super_item())  // File
    {
      if (file_list != nullptr) {
        file_list->AddItem(sub_item);
      }

      if (!skip_files) {
        (void)message->add_string(path_field, sub_item->full_path.String());
      }
    } else  // Folder
    {
      folder_count++;
      BString path_with_trailing_slash = sub_item->full_path.String();
      path_with_trailing_slash << '/';
      if (dir_list != nullptr) {
        dir_list->AddItem(sub_item);
      }

      if (skip_files) {
        path_with_trailing_slash << '*';
      }

      (void)message->add_string(path_field, path_with_trailing_slash.String());
    }
  }

  return count_only_files ? count - folder_count : count;
}

void MainWindow::add_list_entry(ListEntry* entry) {
  // NewGUI port: the list takes the entry (it owns its rows); a folder is
  // expanded as the archiver said before it is added
  HashEntry* parent = archiver_->table()->find(entry->dir_path.String());
  ListEntry* parent_entry = parent != nullptr ? parent->clv_item : nullptr;
  if (parent_entry != nullptr &&
      (!parent_entry->m_added || parent_entry == entry)) {
    parent_entry = nullptr;
  }

  if (entry->is_super_item()) {
    list_view_->expand_or_collapse(entry, entry->starts_expanded());
  }

  entry->m_added = true;
  (void)list_view_->add_row(std::unique_ptr<widgets::Row>(entry), parent_entry);
}

int32 MainWindow::add_folders_from_list(int32 index, int32* total_items) {
  // Add split folders at a time, then we will be called again
  // (MessageReceived:msg_add_items), Any messages in between can be processed
  // this way -- for smaller archives (< split folders) add all at once
  const int32 count = dir_list_->CountItems();
  *total_items = count;
  int32 limit = count;
  const int32 split = 60;
  if (count >= split * 2) {
    limit = std::min(count, index + (count / split));
  }

  for (; index < limit; index++) {
    ListEntry* dir_entry =
        static_cast<HashEntry*>(dir_list_->ItemAtFast(index))->clv_item;
    if (dir_entry != nullptr && !dir_entry->m_added) {
      add_list_entry(dir_entry);
    }
  }

  return index;
}

int32 MainWindow::add_items_from_list(int32 index, int32* total_items) {
  // Add split files at a time, then we will be called again
  // (MessageReceived:msg_add_items), Any messages in between can be processed
  // this way -- for smaller archives (< split files) add all at once
  const int32 count = file_list_->CountItems();
  *total_items = count;
  int32 limit = count;
  const int32 split = 300;
  if (count >= split * 2) {
    limit = std::min(count, index + (count / split));
  }

  for (; index < limit; index++) {
    ListEntry* item =
        static_cast<HashEntry*>(file_list_->ItemAtFast(index))->clv_item;
    if (item != nullptr && !item->m_added) {
      add_list_entry(item);
    }
  }

  return index;
}

bool MainWindow::setup_archiver(const char* mime_string) {
  // Initialize archiver based on the passed-in mimeString, else on the type of
  // the file
  log(str(s_detecting), true, false, false);
  BString type;
  if (mime_string != nullptr) {
    type = mime_string;
  } else {
    BNode node(&archive_entry_);
    const BNodeInfo node_info(&node);
    std::array<char, B_MIME_TYPE_LENGTH> buffer{};
    if (node_info.GetType(buffer.data()) == B_OK) {
      type = buffer.data();
    }
  }

  archiver_ = type.Length() > 0 ? archiver_for_mime(type.String()) : nullptr;
  if (archiver_ == nullptr)  // Handle unsupported types
  {
    log(str(s_detecting_failed), false, false, false);
    BString err_str = str(s_bad_mime_type);
    err_str.ReplaceAll("%s", archive_path_.Leaf());
    tell(make_alert("error", err_str.String(), str(s_ok)));
    return false;
  }

  log(str(s_loading_done), false, false, false);
  log(str(s_verifying_archiver), true, false, false);
  const status_t err_code = archiver_->init_check();
  if (err_code !=
      bzr_done)  // Type is supported, but add-on has error initializing
  {
    switch (err_code) {
      case bzr_binary_missing:  // Add-on couldn't trace its binary
      {
        log(str(s_detecting_failed), false, false, false);
        show_archiver_errors(err_code);
        return false;
      }

      case bzr_optional_binary_missing:  // Add-on couldn't find a non-critical
                                         // binary (optional)
      {
        log(str(s_detecting_partially_failed), false, false, false);
        show_archiver_errors(err_code);
        break;
      }
      default:
        break;
    }
  } else {
    log(str(s_sucess), false, false, false);
  }

  init_archiver();
  return true;
}

void MainWindow::init_archiver() {
  // NewGUI port: the folding comes from the menu (Haiku's version took it from
  // the saved state only)
  const int32 folding = main_menu_->folding_menu->find_marked_index();
  archiver_->set_folding_level((int8)(folding >= 0 ? folding : 3));
  archiver_->set_icon_list(BitmapPool::current()->icon_list);
  archiver_->set_settings_directory_path(settings_directory());
  if (archiver_->needs_temp_directory()) {
    archiver_->set_temp_directory_path(make_temp_directory());
  }

  // Remove the "Comments" menu-item if the Archiver's format doesn't support
  // comments
  if (!archiver_->supports_comment()) {
    if (widgets::MenuItem* item =
            main_menu_->actions_menu->find_item(msg_actions_comment)) {
      (void)main_menu_->actions_menu->remove_item(item);
    }
  }

  if (!archiver_->supports_password()) {
    if (widgets::MenuItem* item =
            main_menu_->file_menu->find_item(msg_file_password)) {
      (void)main_menu_->file_menu->remove_item(item);
      // Remove separator item at the end
      (void)main_menu_->file_menu->remove_items(
          main_menu_->file_menu->count_items() - 1, 1);
    }
  }

  // The settings of the archiver: its defaults, then those kept with the
  // archive
  archiver_->load_settings_menu();
  Message ark_state;
  if (!create_mode_ && load_archiver_from_archive(ark_state) &&
      prefs_state().find_bool_def(pf_restore_ark, true)) {
    archiver_->set_settings_state(ark_state);
  }

  // NewGUI port: also while creating (Haiku's version put the menu into the add
  // panel then)
  if (archiver_->settings_menu() != nullptr) {
    add_archiver_menu();
  }
}

void MainWindow::add_archiver_menu() {
  if (archiver_->settings_menu() == nullptr) {
    return;
  }

  // NewGUI port: the window's menu bar takes the archiver's menu (a menu owns
  // its submenus)
  std::unique_ptr<widgets::Menu> settings_menu =
      archiver_->release_settings_menu();
  if (settings_menu == nullptr) {
    return;
  }

  settings_menu->add_item(
      std::make_unique<widgets::MenuItem>(
          str(s_save_as_default),
          std::make_unique<Message>(msg_save_ark_as_default)),
      0);
  settings_menu->add_item(
      std::make_unique<widgets::MenuItem>(
          str(s_save_to_archive),
          std::make_unique<Message>(msg_save_ark_to_archive)),
      1);
  settings_menu->add_item(std::make_unique<widgets::SeparatorItem>(), 2);
  (void)main_menu_->add_item(
      std::move(settings_menu),
      main_menu_->index_of(main_menu_->settings_menu) + 1);
}

void MainWindow::open_archive() {
  // Setup the archiver and get mime from ValidateFileType (NULL if its
  // available in the BNodeInfo or
  //     NULL if no mime string or extension was recognized, if no mimestring
  //     but extension, then
  //  a mime string from the rules would be returned
  const BString mime = rule_mgr_->validate_file_type(&archive_path_);
  const bool ready = setup_archiver(mime.IsEmpty() ? nullptr : mime.String());
  if (!ready) {
    delete archiver_;
    archiver_ = nullptr;
    return;
  }

  log(str(s_loading_archive));

  auto* open_msg = new Message('open');
  (void)open_msg->add_pointer(archiver_ptr_field, (void*)archiver_);
  (void)open_msg->add_string(path_field, archive_path());

  // NewGUI port: if the thread runs longer than 1.6 seconds, the status window
  // comes up (Haiku's version polled the thread for that long); the window does
  // not close before the thread is done
  opening_ = true;
  open_status_wnd_ = std::make_unique<StatusWindow>(
      str(s_preparing_for_open), Messenger(this), str(s_please_wait), nullptr);
  open_timer_ = std::make_unique<MessageRunner>(
      Messenger(this), Message(msg_open_slow), Clock::Time(1600000), 1);
  start_thread(opener, "_opener", open_msg);
}

void MainWindow::open_archive_part_two(status_t result) {
  open_timer_.reset();
  open_status_wnd_.reset();
  if (status_wnd_.is_valid()) {
    (void)status_wnd_.send_message(msg_close);
  }

  set_busy_state(true);
  adjust_columns();
  if (result == bzr_errstream_found) {
    bad_archive_ = true;
  }

  update_new_window();
}

// -- Add Functions ---

int32 MainWindow::add_folders_from_list(BList* folder_list, int32 index) {
  // CALLED ONLY WHEN ADDING FOLDERS TO EXISTING ARCHIVE -- a part at a time for
  // big lists (NewGUI port: returns the index to go on with; Haiku's version
  // returned a count of the added)
  const int32 count = folder_list->CountItems();
  int32 limit = count;
  const int32 split = 60;
  if (count >= split * 2) {
    limit = std::min(count, index + (count / split));
  }

  for (; index < limit; index++) {
    ListEntry* dir_entry =
        static_cast<HashEntry*>(folder_list->ItemAtFast(index))->clv_item;
    if (dir_entry != nullptr && !dir_entry->m_added) {
      add_list_entry(dir_entry);
    }
  }

  return index;
}

int32 MainWindow::add_items_from_list(BList* file_list, int32 index) {
  // CALLED ONLY WHEN ADDING FILES TO EXISTING ARCHIVE -- a part at a time for
  // big lists
  const int32 count = file_list->CountItems();
  int32 limit = count;
  const int32 split = 300;
  if (count >= split * 2) {
    limit = std::min(count, index + (count / split));
  }

  for (; index < limit; index++) {
    ListEntry* item =
        static_cast<HashEntry*>(file_list->ItemAtFast(index))->clv_item;
    if (item != nullptr && !item->m_added) {
      add_list_entry(item);
    }
  }

  return index;
}

bool MainWindow::drag_selection(gfx::Point where) {
  // NewGUI port: the entries are extracted to a temporary folder at once and
  // the files there are dragged, to other programs as file:// URLs (Haiku's
  // version dragged a message that Tracker answered with the folder of the
  // drop, then extracted there)
  if (archiver_ == nullptr || running_threads_ > 0 || opening_) {
    return false;
  }

  std::vector<ListEntry*> selection = list_view_->selection();
  std::set<ListEntry*> selected(selection.begin(), selection.end());
  auto folder_selected = [this, &selected](ListEntry* entry) {
    for (ListEntry* parent = list_view_->superitem(entry); parent != nullptr;
         parent = list_view_->superitem(parent)) {
      if (selected.contains(parent)) {
        return true;
      }
    }
    return false;
  };

  // What to extract: the selected files, and the selected folders with all
  // their entries
  Message files('drag');
  std::vector<ListEntry*> dragged;
  for (ListEntry* entry : selection) {
    if (folder_selected(entry)) {
      continue;
    }

    dragged.push_back(entry);
    if (entry->is_super_item()) {
      add_folder_to_message(entry, &files, true);
    } else {
      (void)files.add_string(path_field, entry->full_path.String());
    }
  }
  if (dragged.empty()) {
    return false;
  }

  BString dir_path = make_temp_directory();
  dir_path << "/drag-" << ++drag_count_;
  if (create_directory(dir_path.String(), 0777) != B_OK) {
    return false;
  }

  entry_ref dir_ref;
  BEntry(dir_path.String()).GetRef(&dir_ref);
  public_thread_cancel_ = false;
  if (count_values(files, path_field) > 0 &&
      archiver_->extract(&dir_ref, &files, nullptr, &public_thread_cancel_) !=
          bzr_done) {
    log(str(s_unknown_error), true, true, true);
    return false;
  }

  // What is dragged: the entries, or with "full paths" (kPfDrag) the top
  // folders they are in
  std::set<std::string> paths;
  const bool full_paths = prefs_extract().find_bool_def(pf_drag, true);
  for (ListEntry* entry : dragged) {
    BString path = entry->full_path;
    if (full_paths && path.FindFirst('/') > 0) {
      path.Truncate(path.FindFirst('/'));
    }
    BString full = dir_path;
    full << "/" << path;
    // folders without files come along too
    if (entry->is_super_item()) {
      create_directory(full.String(), 0777);
    }
    paths.insert(full.String());
  }

  Message drag(msg_simple_data);
  for (const std::string& path : paths) {
    (void)drag.add_string(paths_field, path);
  }
  (void)drag.add_string(drag_archive_field, archive_path());

  gfx::Rect row_rect{};
  if (!list_view_->get_row_rect(list_view_->row_at(where), &row_rect)) {
    row_rect = gfx::Rect{where.x, where.y, where.x + 1, where.y + 1};
  }
  list_view_->scroll_view()->drag_message(drag, row_rect);
  return true;
}

void MainWindow::count_complete(Message* message) {
  // Now we really get down to business...
  if (message->get_bool("bzr:canceled", false) ||
      !message->has_int32(files_field)) {
    if (create_mode_) {
      (void)post_message(msg_file_close);
    }
    return;
  }

  add_message_ = std::make_unique<Message>(*message);

  // If drag and drop must be confirmed -- do it
  if (message->has_string(drop_folder_field) &&
      prefs_add().find_bool_def(pf_confirm_drop_add, true)) {
    auto confirm_alert = make_alert("confirm", str(s_confirm_drop_add),
                                    str(s_yes_add), str(s_no));
    confirm_alert->set_shortcut(1, keys::escape);
    ask(std::move(confirm_alert), msg_answer_drop_add);
    return;
  }

  check_add_size();
}

void MainWindow::check_add_size() {
  if (add_message_ == nullptr) {
    return;
  }

  const off_t total_size = add_message_->get_int64(size_field, 0);
  if (prefs_add().find_bool_def(pf_warn_before_add, true)) {
    // if more than "n" MB is being added, warn, get "n" from prefs or default
    // to 100 MB
    if (total_size >
        (off_t)prefs_add().find_int16_def(pf_warn_amount, 100) * 1024 * 1024) {
      BString confirm_str = str(s_many_files_to_add);
      confirm_str.ReplaceAll("%s",
                             locale_string_from_bytes(total_size).String());
      auto confirm_alert =
          make_alert("confirm", confirm_str.String(), str(s_yes_add), str(s_no),
                     nullptr, widgets::AlertType::warning);
      confirm_alert->set_shortcut(1, keys::escape);
      ask(std::move(confirm_alert), msg_answer_add_size);
      return;
    }
  }

  prepare_add();
}

void MainWindow::prepare_add() {
  if (add_message_ == nullptr) {
    return;
  }

  // Add common fields applicable to both "adding at root" or "adding at sub-dir
  // or archive"
  (void)add_message_->set_int32(count_field,
                                add_message_->get_int32(files_field, 0));

  // Into the folder dropped on, else that of the selection
  BString folder;
  if (add_message_->has_string(drop_folder_field)) {
    folder =
        std::string(add_message_->get_string(drop_folder_field, "")).c_str();
  } else if (ListEntry* selected_item = list_view_->first_selected()) {
    // If a folder item is selected, add files inside it otherwise add files
    // inside the directory of the selected file item
    if (selected_item->is_super_item()) {
      folder = selected_item->full_path;
    } else if (selected_item->outline_level() > 0) {
      folder = selected_item->dir_path;
    }
  }
  const bool adding_at_root = folder.Length() == 0;

  add_paths_.clear();
  for (int32 i = 0; i < count_values(*add_message_, paths_field); i++) {
    add_paths_.emplace_back(string_at(*add_message_, paths_field, i).String());
  }
  add_index_ = 0;
  add_skipped_ = 0;
  add_into_folder_ = !adding_at_root;
  add_parent_path_ = folder;

  if (adding_at_root && create_mode_) {
    start_add();
    return;
  }

  confirm_next_add();
}

void MainWindow::confirm_next_add() {
  // Confirms overwriting of files/folders, prevents overwriting of
  // file-with-folder and folder-with-file; if all files are skipped
  // (overwriting skipped) nothing is added (NewGUI port: Haiku's
  // ConfirmAddOperation() asked in a loop; here each answer comes as a message
  // and the confirmation goes on from where it was)
  const int8 warn_type = prefs_add().find_int8_def(pf_replace_files, 1);
  BString parent_path;
  if (add_parent_path_.Length() > 0) {
    parent_path << add_parent_path_ << "/";
  }

  while (add_index_ < add_paths_.size()) {
    const char* path = add_paths_[add_index_].c_str();
    const BString name_buf = leaf_of(path);
    BString buf = parent_path;
    buf << name_buf;
    HashEntry* hash_entry = archiver_->table()->find(buf.String());
    if (hash_entry == nullptr || hash_entry->clv_item == nullptr) {
      add_index_++;
      continue;
    }

    BEntry entry(path, false);
    ListEntry* existing = hash_entry->clv_item;
    const bool existing_entry_super = existing->is_super_item();
    if (existing_entry_super != entry.IsDirectory()) {
      // Trying to add file in place of folder or folder in place of file
      BString error_str = existing_entry_super ? str(s_cannot_add_file)
                                               : str(s_cannot_add_folder);
      error_str.ReplaceAll("%s", name_buf.String());
      tell(make_alert("Error", error_str.String(), str(s_ok), nullptr, nullptr,
                      widgets::AlertType::stop));
      add_message_.reset();
      return;
    }

    time_t mod_time = 0;
    entry.GetModificationTime(&mod_time);
    const ReplaceAnswer answer = replace_answer(warn_type, existing_entry_super,
                                                existing->time_value, mod_time);
    if (answer == ReplaceAnswer::replace) {
      add_index_++;
      continue;
    }
    if (answer == ReplaceAnswer::skip) {
      add_paths_.erase(add_paths_.begin() +
                       static_cast<std::ptrdiff_t>(add_index_));
      add_skipped_++;
      continue;
    }

    const char* last_button = nullptr;
    const BString question =
        replace_question(*existing, entry, name_buf.String(), &last_button);
    ask(make_alert("Confirm", question.String(), str(s_cancel), str(s_skip),
                   last_button),
        msg_answer_add_confirm);
    return;
  }

  if (add_paths_.empty()) {
    add_message_.reset();
    return;
  }

  start_add();
}

BString MainWindow::replace_question(const ListEntry& existing, BEntry& entry,
                                     const char* name,
                                     const char** last_button) const {
  *last_button = str(s_replace);
  if (existing.is_super_item()) {
    BString question = str(s_replacedir_confirm);
    const BPath leaf(existing.full_path.String());
    question.ReplaceAll("%s", leaf.Leaf());
    return question;
  }

  const time_t existing_entry_time = existing.time_value;
  time_t mod_time = 0;
  off_t size = 0;
  entry.GetModificationTime(&mod_time);
  entry.GetSize(&size);
  tm mod_tm{};
  tm existing_time{};
  localtime_r(&mod_time, &mod_tm);
  localtime_r(&existing_entry_time, &existing_time);
  std::array<char, 256> date_time_buf{};
  std::array<char, 256> existing_time_buf{};
  strftime(date_time_buf.data(), 256, "%b %d %Y, %I:%M:%S %p", &mod_tm);
  strftime(existing_time_buf.data(), 256, "%b %d %Y, %I:%M:%S %p",
           &existing_time);

  BString question;
  if (archiver_->can_replace_files()) {
    question = str(s_overwrite_confirm);
  } else {
    question = str(s_append_confirm);
    *last_button = str(s_append);
  }

  const BPath existing_leaf(existing.full_path.String());
  question.ReplaceAll("\t", "    ");
  question.ReplaceAll("%s1", existing_leaf.Leaf());
  question.ReplaceAll("%z1",
                      locale_string_from_bytes(existing.m_length).String());
  question.ReplaceAll("%d1", existing_time_buf.data());
  question.ReplaceAll("%s2", name);
  question.ReplaceAll("%z2", locale_string_from_bytes(size).String());
  question.ReplaceAll("%d2", date_time_buf.data());
  return question;
}

void MainWindow::confirm_add_answer(int32 which) {
  if (add_message_ == nullptr || add_index_ >= add_paths_.size()) {
    return;
  }

  if (which == 0L)  // Cancel
  {
    add_message_.reset();
    return;
  }
  if (which == 1L)  // Skip
  {
    add_paths_.erase(add_paths_.begin() +
                     static_cast<std::ptrdiff_t>(add_index_));
    add_skipped_++;
  } else {  // Replace or append
    add_index_++;
  }

  confirm_next_add();
}

void MainWindow::start_add() {
  std::unique_ptr<Message> copy_msg = std::move(add_message_);
  if (copy_msg == nullptr) {
    return;
  }

  (void)copy_msg->remove_name(paths_field);
  for (const std::string& path : add_paths_) {
    (void)copy_msg->add_string(paths_field, path);
  }
  (void)copy_msg->remove_name(window_messenger);
  (void)copy_msg->remove_name(status_ptr_field);
  (void)copy_msg->remove_name(cancel_field);
  (void)copy_msg->remove_name(drop_folder_field);

  if (add_into_folder_) {
    // Adding inside a folder of the archive: the files are copied to the same
    // folder in the temporary directory first, from where the archiver adds
    // them
    const char* item_path = add_parent_path_.String();
    copy_msg->what = msg_actions_add;
    make_temp_directory();
    BString copy_to_dir = temp_dir_path_;
    copy_to_dir << "/" << item_path;
    create_directory(copy_to_dir.String(), 0777);

    (void)copy_msg->add_string(temp_path_field, copy_to_dir.String());
    (void)copy_msg->add_string(launch_dir_field, temp_dir_path_.String());
    (void)copy_msg->set_string(progress_action_field, str(s_copying));
    (void)copy_msg->set_string(preparing_field, str(s_preparing_for_add));
    (void)copy_msg->add_string(super_item_path_field,
                               item_path);  // Will be used in _copier

    volatile bool* cancel = nullptr;
    auto progress_wnd = std::make_unique<ProgressWindow>(
        Messenger(this), copy_msg.get(), cancel);
    progress_wnd->show();
    if (auto messenger = Looper::run(std::move(progress_wnd))) {
      progress_wnd_ = *messenger;
    }

    (void)copy_msg->add_messenger(progress_messenger_field, progress_wnd_);
    (void)copy_msg->add_pointer(cancel_field, (void*)cancel);
    log(str(s_preparing_for_add), true, false, false);
    log(" ", false, false, false);
    start_thread(copier, "_copier", copy_msg.release());
  } else  // user is adding at the root of the archive so DON'T copy files to
          // temp
  {
    copy_msg->what = msg_ready_to_add;
    (void)copy_msg->add_int32(
        result_field,
        msg_skipped);  // Tell READY_TO_ADD we skipped the copying of files
    (void)copy_msg->add_bool("bzr:direct",
                             true);  // and that no thread was started

    // The launching directory is the folder of the files (NewGUI port: the file
    // panel's folder)
    const BPath launch_path(add_paths_.front().c_str());
    BPath parent;
    launch_path.GetParent(&parent);
    (void)copy_msg->add_string(launch_dir_field, parent.Path());
    for (size_t i = add_paths_.size(); i-- > 0;) {
      (void)copy_msg->add_string(path_field,
                                 leaf_of(add_paths_[i].c_str()).String());
    }

    (void)post_message(*copy_msg);
  }
}

void MainWindow::show_add_panel() {
  // NewGUI port: the system's dialog picks files and folders; the password
  // field and the archiver's menu of Haiku's panel are not ported yet
  if (add_panel_ == nullptr) {
    add_panel_ = std::make_unique<widgets::FilePanel>(
        widgets::FilePanelMode::open, Messenger(this),
        prefs_paths().get_string(pf_def_add_path, ""),
        widgets::NodeFlavor::file | widgets::NodeFlavor::directory |
            widgets::NodeFlavor::symlink,
        true, std::make_unique<Message>(msg_add));
    add_panel_->set_button_label(widgets::FilePanelButton::default_button,
                                 str(s_add_button));
  }

  BString title_str = str(s_add_panel_title);
  title_str << " " << archive_path_.Leaf();
  add_panel_->set_title(title_str.String());
  (void)add_panel_->show();
}

// --- Settings Functions ---

void MainWindow::save_settings_as_defaults() const {
  // Save interface, folding state to settings file
  Message msg('bezr');
  get_state(msg);
  auto flattened = msg.flatten();
  if (!flattened) {
    return;
  }

  BString path = settings_directory();
  path << "/" << settings_mainwindow;
  BFile file(path.String(), B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);
  (void)file.Write(flattened->data(), flattened->size());
}

void MainWindow::save_settings_to_archive(const Message* message) {
  // Save interface, folding state to the archive as an attribute
  Message msg('bezr');

  // If no "message" is provided, save the current state
  if (message == nullptr) {
    get_state(msg);

    // Cache the UI state -- see the destructor for why
    cache_state(cached_ui_state_, msg);
  } else {  // save the state that is passed in "message"
    msg = *message;
  }

  // Proceed to writing state as attributes (NewGUI port: NewGUI's flattened
  // format)
  auto flattened = msg.flatten();
  if (!flattened) {
    return;
  }

  BNode archive_node(&archive_entry_);
  (void)archive_node.WriteAttr(ui_attribute, B_MESSAGE_TYPE, 0,
                               flattened->data(), flattened->size());
}

void MainWindow::save_archiver_to_archive(const Message* message) {
  // Save archiver menu to archive (NewGUI port: which of its items are marked;
  // Haiku's version archived the whole menu)
  if (archiver_->settings_menu() == nullptr) {
    return;
  }

  Message msg('arkv');

  // If no "message" is passed save the current archiver menu
  if (message == nullptr) {
    archiver_->get_settings_state(msg);

    // Cache the archiver state
    cache_state(cached_ark_state_, msg);
  } else {  // else save the state in "message" that is passed
    msg = *message;
  }

  auto flattened = msg.flatten();
  if (!flattened) {
    return;
  }

  BNode archive_node(&archive_entry_);
  (void)archive_node.WriteAttr(ark_attribute, B_MESSAGE_TYPE, 0,
                               flattened->data(), flattened->size());
}

namespace {

bool read_message_attribute(const BEntry& entry, const char* name,
                            Message& message) {
  const BNode node(&entry);
  attr_info attrib_info;
  if (node.InitCheck() != B_OK ||
      node.GetAttrInfo(name, &attrib_info) != B_OK || attrib_info.size <= 0 ||
      attrib_info.size > 1024L * 1024L) {
    return false;
  }

  std::vector<std::byte> buffer((size_t)attrib_info.size);
  if (std::cmp_not_equal(
          node.ReadAttr(name, B_MESSAGE_TYPE, 0, buffer.data(), buffer.size()),
          buffer.size())) {
    return false;
  }

  return message.unflatten(buffer).has_value();
}

}  // namespace

bool MainWindow::load_archiver_from_archive(Message& state) {
  // Load archiver settings from archive's attribute
  if (!read_message_attribute(archive_entry_, ark_attribute, state)) {
    return false;
  }

  // Cache the archiver state
  cache_state(cached_ark_state_, state);
  return true;
}

void MainWindow::load_settings_from_archive(const char* path) {
  // This function is usually called even before the window's Show()
  // So that it won't look ugly (resizing the window after showing it)
  Message msg;
  const BEntry entry(path);
  if (prefs_state().find_bool_def(pf_restore_ui, true) &&
      read_message_attribute(entry, ui_attribute, msg)) {
    // Cache the UI state
    cache_state(cached_ui_state_, msg);
    set_state(msg);
  } else {
    load_default_settings();
  }
}

void MainWindow::load_default_settings() {
  // Public function as it is called from the application
  // Load UI settings file
  BString path = settings_directory();
  path << "/" << settings_mainwindow;
  BFile file(path.String(), B_READ_ONLY);
  off_t size = 0;
  if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size <= 0 ||
      size > 1024L * 1024L) {
    return;
  }

  std::vector<std::byte> data((size_t)size);
  if (std::cmp_not_equal(file.Read(data.data(), data.size()), data.size())) {
    return;
  }

  Message msg;
  if (msg.unflatten(data).has_value()) {
    set_state(msg);
  }
}

void MainWindow::cache_state(std::unique_ptr<Message>& cache,
                             const Message& msg) {
  // Cache the UI state message in a cached member variable
  // The reason why we cache states is because when the user saves the state
  // (UI/archiver) and then does an operation like Add, the saved state
  // (attributes) are blown away (by zip etc) so we cache what we save (if user
  // saves) and resave the cached state when we quit
  cache = std::make_unique<Message>(msg);
}

void MainWindow::set_state(const Message& msg) {
  // Restore window size
  if (auto rect = msg.find_rect(window_size_field);
      rect.has_value() && rect->width() > 0 && rect->height() > 0) {
    move_to({rect->x0, rect->y0});
    resize_to(rect->width(), rect->height());
  }

  // Restore toolbar, infobar and action-log visibility
  if (!msg.get_bool(tool_bar_field, true) && tool_bar_->is_shown()) {
    toggle_tool_bar();
  }
  if (!msg.get_bool(info_bar_field, true) && info_bar_->is_shown()) {
    toggle_info_bar();
  }
  if (!msg.get_bool(splitter_field, true) && !log_hidden_) {
    toggle_action_log();
  }

  // Restore folding options
  if (msg.has_int8(folding_field)) {
    if (widgets::MenuItem* item =
            main_menu_->folding_menu->item_at(msg.get_int8(folding_field, 3))) {
      item->set_marked(true);
    }
  }

  // Restore listview state
  if (auto list_state = msg.find_message(list_view_state_field)) {
    list_view_->set_state(&*list_state);
  }

  // Restore the sizes of the list and the log (NewGUI port: the weights of the
  // split view)
  if (auto splitter_state = msg.find_message(splitter_state_field)) {
    const float list_weight = splitter_state->get_float("weight0", 0);
    const float log_weight = splitter_state->get_float("weight1", 0);
    if (list_weight > 0 && log_weight > 0) {
      split_view_->set_item_weight(0, list_weight, false);
      split_view_->set_item_weight(1, log_weight, true);
    }
  }

  // Restore menu-items to match listview state (the name column is never
  // hidden)
  for (int32 field = field_size; field <= field_crc; field++) {
    if (widgets::MenuItem* item =
            main_menu_->columns_sub_menu->item_at(field)) {
      item->set_marked(list_view_->column_for(field)->is_visible());
    }
  }
}

void MainWindow::get_state(Message& msg) const {
  // Store interface state, folding state to message
  (void)msg.add_bool(tool_bar_field, tool_bar_->is_shown());
  (void)msg.add_bool(info_bar_field, info_bar_->is_shown());
  (void)msg.add_bool(splitter_field, !log_hidden_);
  (void)msg.add_rect(window_size_field, frame());
  (void)msg.add_int8(folding_field,
                     (int8)main_menu_->folding_menu->find_marked_index());

  Message splitter_msg('spst');
  (void)splitter_msg.add_float("weight0", split_view_->item_weight(0));
  (void)splitter_msg.add_float("weight1", split_view_->item_weight(1));
  (void)msg.add_message(splitter_state_field, splitter_msg);

  Message list_msg('list');
  list_view_->get_state(list_msg);
  (void)msg.add_message(list_view_state_field, list_msg);
}

// -- Thread Functions ---

// NewGUI port: the threads get the window's messenger (kWindowMessenger) and
// send it their results; Haiku's version locked the window and called it

namespace {

Archiver* archiver_of(const Message* message) {
  return message_pointer<Archiver>(*message, archiver_ptr_field);
}

volatile bool* cancel_of(const Message* message) {
  return message_pointer<volatile bool>(*message, cancel_field);
}

}  // namespace

int32 MainWindow::viewer(void* arg) {
  std::unique_ptr<Message> message(static_cast<Message*>(arg));
  Archiver* ark = archiver_of(message.get());
  volatile bool* cancel = cancel_of(message.get());
  const Messenger window =
      message->get_messenger(window_messenger, Messenger());
  const Messenger status_wnd =
      message->get_messenger(status_ptr_field, Messenger());
  const BString temp_path = string_at(*message, temp_path_field, 0);
  entry_ref temp_dir_ref;
  BEntry(temp_path.String()).GetRef(&temp_dir_ref);

  // Extract all files in this message to temp and view/open with them
  status_t last_result = bzr_done;
  const int32 count = count_values(*message, path_field);
  for (int32 i = count - 1; i >= 0; i--) {
    if (*cancel) {
      break;
    }

    const BString entry_path = string_at(*message, path_field, i);
    Message msg('msg_');
    (void)msg.add_string(path_field, entry_path.String());

    Message log_msg(msg_log_text);
    (void)log_msg.add_string(text_field, str(s_viewing));
    (void)window.send_message(log_msg);
    (void)log_msg.replace_string(text_field, entry_path.String());
    (void)log_msg.add_bool("new_line", false);
    (void)window.send_message(log_msg);

    const status_t result = ark->extract(&temp_dir_ref, &msg, nullptr, cancel);
    bool file_was_extracted = false;
    if (!*cancel && result == bzr_done) {
      file_was_extracted = open_entry(temp_path.String(), entry_path.String(),
                                      message->what == msg_actions_open_with);
    }

    // Possibly a password error, report it to the MainWindow
    if (!file_was_extracted && ark->supports_password() &&
        result == bzr_password_error) {
      last_result = bzr_password_error;
    }
  }

  (void)status_wnd.send_message(msg_close);
  Message done_msg(msg_view_done);
  (void)done_msg.add_int32(result_field, last_result);
  (void)done_msg.add_bool(fail_on_null_field, true);
  (void)window.send_message(done_msg);
  return bzr_done;
}

int32 MainWindow::counter(void* arg) {
  // Thread that does getting information about a directory
  // such as number of files, folders and size of directory etc.
  // We have put this up in a thread so that for large directories on slower
  // system it will keep the interface responsive
  std::unique_ptr<Message> message(static_cast<Message*>(arg));
  volatile bool* cancel = cancel_of(message.get());
  const Messenger window =
      message->get_messenger(window_messenger, Messenger());
  const Messenger status_wnd =
      message->get_messenger(status_ptr_field, Messenger());

  int32 file_count(0);
  int32 folder_count(0);
  off_t total_size(0);
  const int32 count = count_values(*message, paths_field);
  for (int32 i = count - 1; i >= 0; i--) {
    const BString path = string_at(*message, paths_field, i);
    BEntry entry(path.String(), false);  // Do NOT traverse links
    if (entry.IsDirectory()) {
      get_directory_info(&entry, file_count, folder_count, total_size, cancel);
    } else {
      off_t size = 0;
      entry.GetSize(&size);
      total_size += size;
      file_count++;
    }
  }

  // See we are reusing the message
  message->what = msg_count_complete;
  (void)message->remove_name(cancel_field);
  (void)message->add_int32(
      files_field, file_count);  // Add the critical fields as that is what
  (void)message->add_int32(folders_field,
                           folder_count);  // we are here for in the first place
  (void)message->add_int64(size_field, total_size);
  (void)message->add_bool("bzr:canceled", *cancel);

  (void)status_wnd.send_message(msg_close);
  (void)window.send_message(*message);
  return bzr_done;
}

int32 MainWindow::copier(void* arg) {
  // Copies files to kLaunchDir directory before adding to the archive
  // This is done so that files/folder can be added to any dir inside the
  // archive as we will be launching archive from kLaunchDir
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  status_t result = bzr_done;
  volatile bool* cancel = cancel_of(msg.get());
  const Messenger window = msg->get_messenger(window_messenger, Messenger());
  Messenger messenger =
      msg->get_messenger(progress_messenger_field, Messenger());
  const BString dir_in_archive = string_at(*msg, super_item_path_field, 0);
  const BString temp_dir = string_at(*msg, temp_path_field, 0);

  // Now we must copy the paths to the launchDir folder
  BDirectory dest_dir(temp_dir.String());
  const int32 count = count_values(*msg, paths_field);
  for (int32 i = count - 1; i >= 0; i--) {
    if ((cancel != nullptr) && *cancel) {
      break;
    }

    const BString path = string_at(*msg, paths_field, i);
    BEntry entry(path.String(), false);  // Do NOT TRAVERSE LINKS
    if (entry.IsDirectory()) {
      result = copy_directory(&entry, &dest_dir, &messenger, cancel);
    } else {
      result = copy_file(&entry, &dest_dir, &messenger, cancel);
    }

    // Make message have new relative paths as THOSE are the refs that will
    // be added to the archive as they are copied now to a temp dir
    BString rel_path = dir_in_archive;
    rel_path << '/' << leaf_of(path.String());
    (void)msg->add_string(path_field, rel_path.String());
  }

  (void)messenger.send_message(msg_close);

  // Don't delete kLaunchDir as msg_ready_to_add of MessageReceived needs it
  (void)msg->remove_name(progress_messenger_field);
  (void)msg->remove_name(cancel_field);
  msg->what = msg_ready_to_add;
  (void)msg->set_int32(result_field, result);
  (void)window.send_message(*msg);
  return B_OK;
}

int32 MainWindow::extractor(void* arg) {
  // Thread that does extraction
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  Archiver* ark = archiver_of(msg.get());
  volatile bool* cancel = cancel_of(msg.get());
  const Messenger window = msg->get_messenger(window_messenger, Messenger());
  Messenger messenger =
      msg->get_messenger(progress_messenger_field, Messenger());
  const BString dir_path = string_at(*msg, paths_field, 0);
  entry_ref ref_to_dir;
  BEntry(dir_path.String()).GetRef(&ref_to_dir);

  status_t result = 0;
  if (!msg->get_bool(all_files_field, true)) {
    Message selection = msg->find_message(file_list_field).value_or(Message());
    result = ark->extract(&ref_to_dir, &selection, &messenger, cancel);
  } else {
    result = ark->extract(&ref_to_dir, nullptr, &messenger, cancel);
  }

  (void)messenger.send_message(msg_close);
  Message back_message(msg_extract_done);
  (void)back_message.add_int32(result_field, result);
  (void)back_message.add_string(paths_field, dir_path.String());
  (void)window.send_message(back_message);
  return result;
}

int32 MainWindow::adder(void* arg) {
  // Thread that does adding of files to archive
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  Archiver* ark = archiver_of(msg.get());
  volatile bool* cancel = cancel_of(msg.get());
  const Messenger window = msg->get_messenger(window_messenger, Messenger());
  Messenger messenger =
      msg->get_messenger(progress_messenger_field, Messenger());
  const BString relative_path = string_at(*msg, launch_dir_field, 0);
  const bool create_mode = msg->get_bool(create_mode_field, false);

  status_t result = 0;
  Message newly_added_paths;
  if (create_mode) {
    BPath archive_path(string_at(*msg, "bzr:archive_path", 0).String());
    result = ark->create(&archive_path, relative_path.String(), msg.get(),
                         &newly_added_paths, &messenger, cancel);
  } else {
    result = ark->add(false, relative_path.String(), msg.get(),
                      &newly_added_paths, &messenger, cancel);
  }

  (void)messenger.send_message(msg_close);
  Message back_message(msg_add_done);
  (void)back_message.add_int32(result_field, result);
  (void)back_message.add_message(file_list_field, newly_added_paths);
  (void)window.send_message(back_message);
  return result;
}

int32 MainWindow::deletor(void* arg) {
  // Thread that does the deleting of files from archive
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  Archiver* ark = archiver_of(msg.get());
  volatile bool* cancel = cancel_of(msg.get());
  const Messenger window = msg->get_messenger(window_messenger, Messenger());
  Messenger messenger =
      msg->get_messenger(progress_messenger_field, Messenger());
  Message selection = msg->find_message(file_list_field).value_or(Message());

  char* output_str = nullptr;
  const status_t result =
      ark->delete_files(output_str, &selection, &messenger, cancel);
  (void)messenger.send_message(msg_close);

  Message back_message(msg_delete_done);
  (void)back_message.add_int32(result_field, result);
  if (output_str != nullptr) {
    (void)back_message.add_string(text_field, output_str);
    delete[] output_str;
  }
  (void)window.send_message(back_message);
  return result;
}

int32 MainWindow::tester(void* arg) {
  // Thread that does the testing
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  Archiver* ark = archiver_of(msg.get());
  volatile bool* cancel = cancel_of(msg.get());
  const Messenger window = msg->get_messenger(window_messenger, Messenger());
  Messenger messenger =
      msg->get_messenger(progress_messenger_field, Messenger());

  char* output_str = nullptr;
  const status_t result = ark->test(output_str, &messenger, cancel);
  (void)messenger.send_message(msg_close);

  Message back_message(msg_test_done);
  (void)back_message.add_int32(result_field, result);
  if (output_str != nullptr) {
    (void)back_message.add_string(text_field, output_str);
    delete[] output_str;
  }
  (void)window.send_message(back_message);
  return result;
}

int32 MainWindow::opener(void* arg) {
  // Thread that does the opening
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  Archiver* ark = archiver_of(msg.get());
  const Messenger window = msg->get_messenger(window_messenger, Messenger());
  entry_ref ref;
  BEntry(string_at(*msg, path_field, 0).String()).GetRef(&ref);

  const status_t result = ark->open(&ref);
  Message back_message(msg_open_part_two);
  (void)back_message.add_int32(result_field, result);
  (void)window.send_message(back_message);
  return result;
}

// --- Miscellaneous ---

void MainWindow::add_new_folder() {
  // Create a new blank folder and add it to the archive
  if (archiver_ == nullptr || running_threads_ > 0) {
    return;
  }

  if (!archive_entry_.Exists()) {
    show_ark_path_error();
    return;
  }

  // Check if archiver can add files
  if (!can_add_files()) {
    return;
  }

  // 0.06: Check if the archiver can add empty folders
  if (!archiver_->can_add_empty_folders()) {
    show_op_not_supported();
    return;
  }

  // Check if archive is on writable partition
  if (!can_write_archive()) {
    return;
  }

  ListEntry* selected_item = list_view_->first_selected();
  const bool adding_at_root =
      (selected_item == nullptr) ||
      (!selected_item->is_super_item() && selected_item->outline_level() == 0L);

  BString parent_path;
  if (!adding_at_root) {
    parent_path = selected_item->is_super_item() ? selected_item->full_path
                                                 : selected_item->dir_path;
  }

  BString create_dir_str = str(s_create_directory_under);
  create_dir_str.ReplaceAll(
      "%s", adding_at_root ? str(s_root) : parent_path.String());

  // NewGUI port: the name comes back as msg_answer_new_folder (Haiku's
  // GetInput() waited for it)
  auto answer = std::make_unique<Message>(msg_answer_new_folder);
  (void)answer->add_string(super_item_path_field, parent_path.String());
  auto dir_alert = std::make_unique<InputAlert>(
      create_dir_str.String(), str(s_directory_name), "", false, str(s_cancel),
      str(s_create), nullptr, Messenger(this), std::move(answer));
  widgets::TextView* text_view = dir_alert->text_control()->text_view();
  for (const char character : {':', '*', '/', '\\'}) {
    text_view->disallow_char(static_cast<uint8>(character));
  }
  text_view->set_max_bytes(B_FILE_NAME_LENGTH);
  dir_alert->show();
  (void)Looper::run(std::move(dir_alert));
}

void MainWindow::create_folder(Message* message) {
  // The answer of add_new_folder(): the folder is made in the temporary folder
  // and added from there
  const std::string folder_name(message->get_string(input_text_field, ""));
  const BString parent_path(
      std::string(message->get_string(super_item_path_field, "")).c_str());
  if (archiver_ == nullptr || folder_name.empty() || running_threads_ > 0) {
    return;
  }

  make_temp_directory();
  BString mkdir_path = temp_dir_path_;
  mkdir_path << "/";
  BString folder_path;
  if (parent_path.Length() > 0) {
    mkdir_path << parent_path << "/";
    folder_path << parent_path << "/";
  }
  folder_path << folder_name.c_str();
  mkdir_path << folder_name.c_str();

  // Make sure folderPath is unique
  if (archiver_->table()->find(folder_path.String()) != nullptr) {
    tell(make_alert("Error", str(s_folder_already_exists), str(s_ok)));
    return;
  }

  log(str(s_creating_folder), true, false, false);
  log(" ", false, false, false);

  // NewGUI port: the archiver adds it here at once (Haiku's version showed a
  // status window meanwhile, which could not draw while the window's thread was
  // busy)
  create_directory(mkdir_path.String(), 0777);
  Message add_msg;
  (void)add_msg.add_string(path_field, folder_path.String());
  Message newly_added_paths;
  const status_t result =
      archiver_->add(false, temp_dir_path_.String(), &add_msg,
                     &newly_added_paths, nullptr, nullptr);

  Message done_msg(msg_add_done);
  (void)done_msg.add_int32(result_field, result);
  (void)done_msg.add_message(file_list_field, newly_added_paths);
  (void)done_msg.add_bool("bzr:direct", true);
  (void)post_message(done_msg);
}

void MainWindow::edit_comment(bool fail_if_no_comment) {
  if ((archiver_ != nullptr) && archiver_->supports_comment()) {
    char* comment_str = nullptr;
    archiver_->get_comment(comment_str);
    if (!fail_if_no_comment ||
        ((comment_str != nullptr) && strlen(comment_str) > 0L)) {
      auto comment_wnd = std::make_unique<CommentWindow>(
          Messenger(this), title().c_str(), comment_str, nullptr);
      comment_wnd->show();
      (void)Looper::run(std::move(comment_wnd));
    }
    delete[] comment_str;
  }
}

const char* MainWindow::make_temp_directory() {
  if (temp_dir_ == nullptr) {
    temp_dir_path_ = create_temp_directory(nullptr, &temp_dir_, true);
  }

  return temp_dir_path_.String();
}

void MainWindow::view_files(uint32 what, const Message& files) {
  if (running_threads_ > 0) {
    return;
  }

  // Create temp directory if needed
  make_temp_directory();
  public_thread_cancel_ = false;
  auto status_wnd = std::make_unique<StatusWindow>(
      str(s_extracting), Messenger(this), str(s_please_wait),
      &public_thread_cancel_);
  status_wnd->show();
  if (auto messenger = Looper::run(std::move(status_wnd))) {
    status_wnd_ = *messenger;
  }

  auto* view_msg = new Message(what);
  for (int32 i = 0; i < count_values(files, path_field); i++) {
    (void)view_msg->add_string(path_field,
                               string_at(files, path_field, i).String());
  }
  (void)view_msg->add_pointer(archiver_ptr_field, (void*)archiver_);
  (void)view_msg->add_pointer(cancel_field, (void*)(&public_thread_cancel_));
  (void)view_msg->add_messenger(status_ptr_field, status_wnd_);
  (void)view_msg->add_string(temp_path_field, temp_dir_path_.String());

  // Make extraction (viewing) on separate thread as it will not freeze the
  // interface while extracting large files
  start_thread(viewer, "_viewer", view_msg);
}

void MainWindow::empty_list_view_if_needed() {
  // An archiver that cannot open a part reads the whole archive again: the list
  // starts anew (NewGUI port: the table's entries forget the rows first, the
  // archiver deletes the table)
  if (!archiver_->can_partially_open()) {
    for (BList* list : {file_list_, dir_list_}) {
      for (int32 i = 0; list != nullptr && i < list->CountItems(); i++) {
        static_cast<HashEntry*>(list->ItemAtFast(i))->clv_item = nullptr;
      }
    }
    list_view_->make_empty();
    archive_size_ = 0;
  }
}

void MainWindow::show_ark_path_error() const {
  log(str(s_archive_path_error), true, true, true);
  tell(make_alert("Error", str(s_archive_path_error_long), str(s_ok), nullptr,
                  nullptr, widgets::AlertType::stop));
}

void MainWindow::show_op_not_supported() const {
  log(str(s_op_failed), true, false, false);
  tell(make_alert("Cannot operate", str(s_not_supported), str(s_ok), nullptr,
                  nullptr, widgets::AlertType::stop));
}

void MainWindow::show_read_only_error() {
  tell(make_alert("Cannot operate", str(s_read_only_error), str(s_ok), nullptr,
                  nullptr, widgets::AlertType::stop));
}

bool MainWindow::can_add_files() const {
  // Return true if the archiver supports adding of files (eg: not possible for
  // pure gzip, bzip2)
  if ((archiver_ != nullptr) && !archiver_->can_add_files()) {
    show_op_not_supported();
    return false;
  }

  return true;
}

bool MainWindow::can_write_archive() const {
  // Since this is ALSO called while creating, don't flag error if archive
  // doesn't exist (NewGUI port: the file system of the archive is asked whether
  // it is read-only)
  if (archive_entry_.Exists()) {
    struct statvfs info{};
    if (statvfs(archive_path(), &info) == 0 && (info.f_flag & ST_RDONLY) != 0) {
      show_read_only_error();
      return false;
    }
  }

  return true;
}

void MainWindow::add_dynamic_extract_paths(widgets::Menu* menu,
                                           bool all_files) const {
  if (archiver_ == nullptr) {
    return;
  }

  int32 added_count = 0L;
  BPath buf_path(archive_path());
  buf_path.GetParent(&buf_path);
  BString buf_str = buf_path.Path();

  Message msg(msg_recent_extract_item);
  (void)msg.add_bool(
      dynamic_field,
      true);  // dynamic prevents it from going to recent-extract-paths
  (void)msg.add_bool(all_files_field, all_files);

  Message parent_msg(msg);
  (void)parent_msg.add_string(path_field, buf_str.String());
  menu->add_item(std::make_unique<widgets::MenuItem>(
                     buf_str.String(), std::make_unique<Message>(parent_msg)),
                 0);
  added_count++;

  buf_str << '/' << stripped_archive_name();
  Message folder_msg(msg);
  (void)folder_msg.add_string(path_field, buf_str.String());
  menu->add_item(std::make_unique<widgets::MenuItem>(
                     buf_str.String(), std::make_unique<Message>(folder_msg)),
                 1);
  added_count++;

  if (menu->count_items() > added_count) {
    menu->add_item(std::make_unique<widgets::SeparatorItem>(), added_count);
  }
}

void MainWindow::add_favorite_extract_paths(widgets::Menu* menu,
                                            bool all_files) const {
  const bool gen_path = prefs_paths().find_bool_def(pf_gen_path, true);
  BString archive_name;
  if (gen_path) {
    archive_name = stripped_archive_name();
  }

  auto fav_path_msg = prefs_paths().find_message(pf_fav_paths_msg);
  if (!fav_path_msg) {
    return;
  }

  int32 added_count = 0L;
  int32 add_index = 0L;
  auto add_item = [&](const BString& path) {
    auto msg = std::make_unique<Message>(msg_recent_extract_item);
    (void)msg->add_bool(
        dynamic_field,
        true);  // dynamic prevents it from going to recent-extract-paths
    (void)msg->add_bool(all_files_field, all_files);
    (void)msg->add_string(path_field, path.String());
    menu->add_item(
        std::make_unique<widgets::MenuItem>(path.String(), std::move(msg)),
        add_index++);
    added_count++;
  };

  for (int32 i = 0; i < count_values(*fav_path_msg, path_field); i++) {
    const BString found_path = string_at(*fav_path_msg, path_field, i);
    add_item(found_path);
    if (gen_path && archive_name.Length() > 0) {
      BString buf_str = found_path;
      buf_str << '/' << archive_name;
      add_item(buf_str);
    }
  }

  if (added_count > 0 && menu->count_items() > added_count) {
    menu->add_item(std::make_unique<widgets::SeparatorItem>(), added_count);
  }
}

BString MainWindow::stripped_archive_name() const {
  // Returns the name of the archive without extension
  BString archive_name = archive_path_.Leaf();
  if (archiver_->archive_extension() != nullptr &&
      archive_name.IFindLast(archiver_->archive_extension()) > 0) {
    archive_name.RemoveLast(archiver_->archive_extension());
  }

  // NewGUI port: Haiku's version took the extensions of the archive types
  // Beezer handles from the MIME database; these are the extensions of Beezer's
  // rules
  const auto archive_extensions = std::to_array<const char*>(
      {".tar", ".zip", ".7z", ".rar", ".lha", ".lzh", ".gz", ".bz2", ".xz",
       ".zst", ".zoo", ".arj"});
  for (const char* extension : archive_extensions) {
    const int32 found = archive_name.IFindLast(extension);
    if (found > 1 &&
        found + (int32)strlen(extension) == archive_name.Length()) {
      archive_name.Remove(found, static_cast<int32>(strlen(extension)));
      break;
    }
  }

  // Some generic hardcoded extensions -- grr!! System don't define these
  // neither do the archivers
  const auto extra_exts =
      std::to_array<const char*>({".pkg", ".jar", ".tgz", ".tbz", ".tbz2"});
  for (const char* extension : extra_exts) {
    const int32 found = archive_name.IFindLast(extension);
    if (found > 1) {
      archive_name.Remove(found, static_cast<int32>(strlen(extension)));
    }
  }

  return archive_name;
}

}  // namespace beezer_app
