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

#include <beezer/beezer.hpp>

#include <beezer/about_window.hpp>
#include <beezer/add_on_window.hpp>
#include <beezer/app_constants.hpp>
#include <beezer/archiver_mgr.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/file_joiner/file_joiner_window.hpp>
#include <beezer/file_splitter/file_splitter_window.hpp>
#include <beezer/image_loader.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/local_utils.hpp>
#include <beezer/main_window.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/prefs_window.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/rule_mgr.hpp>
#include <beezer/startup_window.hpp>
#include <beezer/window_mgr.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <FindDirectory.h>
#include <Path.h>
#include <SupportDefs.h>
#include <libbeezer/archiver.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/file_panel.hpp>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

#ifndef BEEZER_BUILD_DATE
#define BEEZER_BUILD_DATE ""
#endif

Beezer::Beezer(int argc, char** argv)
    : Application(app_signature, argc, argv),
      // NewGUI port: the size Haiku's version took for screens larger than
      // 640x480 (NewGUI has no BScreen; move_on_screen() keeps a window on a
      // smaller one)
      default_window_rect_(gfx::Rect{0, 0, 711, 501}),
      new_window_rect_(default_window_rect_) {
  // NewGUI port: the desktop finds Beezer's desktop file, its name and icon,
  // for its windows and notifications by this ID (Wayland's app_id, X11's
  // WM_CLASS; data/desktop); before use_platform(), which hands it on, and the
  // first window. The ID is a valid one (BeezerAppTest).
  (void)set_app_metadata("Beezer", BEEZER_VERSION, BEEZER_APP_ID);

  // Very important, critically ordered!
  init_paths();
  init_prefs();
  bitmap_pool_ = std::make_unique<BitmapPool>();
  window_mgr_ = std::make_unique<WindowMgr>();

  // Load preferences, recents and all that stuff
  const int8 num_ark = prefs_recent().find_int8_def(pf_num_recent_ark, 10);
  const int8 num_ext = prefs_recent().find_int8_def(pf_num_recent_ext, 5);
  recent_mgr_ = std::make_unique<RecentMgr>(
      num_ark, &prefs_recent_archives(), rit_file,
      prefs_recent().find_bool_def(pf_show_path_in_recent, false));
  extract_mgr_ = std::make_unique<RecentMgr>(num_ext, &prefs_recent_extract(),
                                             rit_folder, true);
  extract_mgr_->set_command(msg_recent_extract_item);
  split_files_mgr_ = std::make_unique<RecentMgr>(5, &prefs_recent_splitfiles(),
                                                 rit_file, true);
  split_dirs_mgr_ = std::make_unique<RecentMgr>(5, &prefs_recent_splitdirs(),
                                                rit_folder, true);
  split_files_mgr_->set_command(msg_recent_split_file);
  split_dirs_mgr_->set_command(msg_recent_split_dir);

  BDirectory settings_dir(settings_path_.c_str());
  rule_mgr_ = std::make_unique<RuleMgr>(&settings_dir, rule_file_name);
}

Beezer::~Beezer() {
  open_file_panel_.reset();
  create_file_panel_.reset();
  close_prefs();
}

void Beezer::ready_to_run() {
  if (n_windows_ == 0 && !startup_wnd_.is_valid() && !add_on_wnd_.is_valid()) {
    show_startup_window(true);
  }
}

bool Beezer::quit_requested() {
  // NewGUI port: a window busy with its archive closes when its work is done;
  // then the last window's msg_unreg_window quits the application (Haiku's
  // version quit the windows as they were)
  quitting_ = true;
  return Application::quit_requested();
}

void Beezer::message_received(Message* message) {
  switch (message->what) {
    case msg_file_new: {
      show_create_panel();
      break;
    }

    case msg_create_requested: {
      create_archive(message);
      break;
    }

    case msg_edit_preferences: {
      on_edit_preferences();
      break;
    }

    case msg_close_prefs: {
      recent_mgr_->set_max_paths(
          prefs_recent().find_int8_def(pf_num_recent_ark, 10));
      recent_mgr_->set_show_full_path(
          prefs_recent().find_bool_def(pf_show_path_in_recent, false));
      extract_mgr_->set_max_paths(
          prefs_recent().find_int8_def(pf_num_recent_ext, 5));

      // Update extract path menu
      window_mgr_->update_from(Messenger(), Message(msg_update_recent), false);
      window_mgr_->update_from(Messenger(), Message(msg_update_interface),
                               false);
      prefs_wnd_ = Messenger();
      break;
    }

    case msg_tools_file_splitter: {
      on_tools_file_splitter(message);
      break;
    }

    case msg_launch_tracker_addon: {
      on_launch_tracker_addon(message);
      break;
    }

    case msg_close_addon: {
      on_close_addon();
      break;
    }

    case msg_close_file_splitter: {
      split_wnd_ = Messenger();
      break;
    }

    case msg_tools_file_joiner: {
      on_tools_file_joiner();
      break;
    }

    case msg_close_file_joiner: {
      join_wnd_ = Messenger();
      break;
    }

    case msg_file_about: {
      on_file_about();
      break;
    }

    case msg_close_about: {
      about_wnd_ = Messenger();
      break;
    }

    case ngui::msg_cancel: {
      on_ngui(message);
      break;
    }

    case msg_close_startup: {
      on_close_startup();
      break;
    }

    case msg_unreg_window: {
      un_register_window();
      break;
    }

    case msg_file_open: {
      show_open_panel();
      break;
    }

    case msg_recent_item: {
      open_paths(message, "refs");
      break;
    }

    case msg_update_recent: {
      // Nothing to do: the startup window builds its menu when it shows it
      break;
    }

    case msg_file_help:
    case msg_prefs_help:
    case msg_addon_help: {
      on_file_help();
      break;
    }

    default:
      Application::message_received(message);
      break;
  }
}

void Beezer::on_edit_preferences() {
  if (!prefs_wnd_.is_valid()) {
    auto prefs_wnd = std::make_unique<PrefsWindow>();
    prefs_wnd->show();
    if (auto messenger = Looper::run(std::move(prefs_wnd))) {
      prefs_wnd_ = *messenger;
    }
  } else {
    (void)prefs_wnd_.send_message(msg_switch_window);
  }
}

void Beezer::on_tools_file_splitter(Message* message) {
  if (!split_wnd_.is_valid()) {
    auto split_wnd = std::make_unique<FileSplitterWindow>(
        split_files_mgr_.get(), split_dirs_mgr_.get());
    split_wnd->show();
    if (auto messenger = Looper::run(std::move(split_wnd))) {
      split_wnd_ = *messenger;
    }

    // message might have the path of a file (an archive's window sends it),
    // so pass it on
    if (message->has_string("paths")) {
      (void)split_wnd_.send_message(*message);
    }
  } else {
    (void)split_wnd_.send_message(msg_switch_window);
  }
}

void Beezer::on_launch_tracker_addon(Message* message) {
  // QuickCreate for the files in "paths" (Haiku's Tracker add-on sent their
  // refs)
  std::vector<std::string> paths;
  for (int32 i = 0; auto value = message->find_string("paths", i); i++) {
    paths.emplace_back(*value);
  }
  show_add_on_window(paths);
}

void Beezer::on_close_addon() {
  add_on_wnd_ = Messenger();
  if (n_windows_ == 0 && !startup_wnd_.is_valid()) {
    (void)post_message(msg_quit_requested);
  }
}

void Beezer::on_tools_file_joiner() {
  if (!join_wnd_.is_valid()) {
    auto join_wnd = std::make_unique<FileJoinerWindow>(split_dirs_mgr_.get());
    join_wnd->show();
    if (auto messenger = Looper::run(std::move(join_wnd))) {
      join_wnd_ = *messenger;
    }
  } else {
    (void)join_wnd_.send_message(msg_switch_window);
  }
}

void Beezer::on_file_about() {
  if (!about_wnd_.is_valid()) {
    auto about_wnd = std::make_unique<AboutWindow>(BEEZER_BUILD_DATE);
    about_wnd->show();
    if (auto messenger = Looper::run(std::move(about_wnd))) {
      about_wnd_ = *messenger;
    }
  } else {
    (void)about_wnd_.send_message(msg_switch_window);
  }
}

void Beezer::on_ngui(Message* message) {
  // The open panel was closed without a choice, or after one
  if (n_windows_ == 0 && !startup_wnd_.is_valid() &&
      message->get_int32("old_what", 0) != (int32)msg_refs_received) {
    (void)post_message(msg_quit_requested);
  }
}

void Beezer::on_close_startup() {
  // Only the startup window that was shown counts; one that did not show
  // (the preferences start with the open panel) closes at once
  const bool was_shown = startup_wnd_.is_valid();
  startup_wnd_ = Messenger();
  if (was_shown && n_windows_ == 0) {
    (void)post_message(msg_quit_requested);
  }
}

void Beezer::on_file_help() {
  const BPath help_file_path(docs_path_.c_str(), "Index.html");
  const BEntry help_file_entry(help_file_path.Path(), true);
  if (!help_file_entry.Exists()) {
    (void)widgets::Alert::go(std::make_unique<widgets::Alert>(
        "error", str(s_help_file_not_found), str(s_ok), "", "",
        ButtonWidth::as_usual, widgets::AlertType::stop));
  } else {
    open_entry(docs_path_.c_str(), "Index.html", false);
  }
}

void Beezer::refs_received(Message* message) {
  // NewGUI: the paths of files in "paths" (the open panel, files dropped on the
  // startup window)
  open_paths(message, "paths");
}

void Beezer::argv_received(std::span<const std::string> arguments) {
  // "--create <files>": QuickCreate, an archive of the files (Haiku's Tracker
  // add-on)
  if (!arguments.empty() &&
      (arguments[0] == "--create" || arguments[0] == "-c")) {
    show_add_on_window(
        std::vector<std::string>(arguments.begin() + 1, arguments.end()));
    return;
  }

  // The archives named on the command line (NewGUI passes the arguments after
  // the program's name)
  for (const auto& argument : arguments) {
    const BEntry entry(argument.c_str(), true);
    BPath path;
    if (entry.Exists() && entry.GetPath(&path) == B_OK) {
      register_window(path.Path());
    }
  }
}

void Beezer::show_add_on_window(const std::vector<std::string>& paths) {
  if (add_on_wnd_.is_valid()) {
    (void)add_on_wnd_.send_message(msg_switch_window);
    return;
  }

  // The files that are there (none: the window waits for files dropped on it)
  std::vector<std::string> existing;
  for (const std::string& path : paths) {
    if (BEntry(path.c_str(), false).Exists()) {
      existing.push_back(path);
    }
  }

  auto add_on_wnd = std::make_unique<AddOnWindow>(existing);
  add_on_wnd->show();
  if (auto messenger = Looper::run(std::move(add_on_wnd))) {
    add_on_wnd_ = *messenger;
  }
}

void Beezer::open_paths(const Message* message, const char* field) {
  for (const FieldInfo& info : message->fields(TypeCode::string)) {
    if (info.name != field) {
      continue;
    }

    for (int32 i = info.count - 1; i >= 0; i--) {
      auto value = message->find_string(field, i);
      if (!value) {
        continue;
      }

      const BEntry entry(std::string(*value).c_str(), true);  // Traverse link
      BPath path;
      if (entry.Exists() && entry.GetPath(&path) == B_OK) {
        register_window(path.Path());
      }
    }
  }
}

Messenger Beezer::register_window(const char* path) {
  new_window_rect_.offset_by(15, 15);
  if (new_window_rect_.x0 - default_window_rect_.x0 > 10 * 15) {
    new_window_rect_ = default_window_rect_;
  }

  if (path != nullptr) {
    // Try and locate the window that has this file open, if so activate THAT
    // window and return
    Messenger window = window_for_path(path);
    if (window.is_valid()) {
      (void)window.send_message(msg_switch_window);
      return window;
    }
  }

  return create_window(path);
}

void Beezer::un_register_window() {
  // Decrement the REAL window count, if zero quit the entire app
  if (n_windows_ > 0) {
    n_windows_--;
  }

  // If File->Quit was used, we quit the app, otherwise when File->Close is used
  // and if its the last window, bring back the startup window (if prefs allows
  // it or else quit)
  if (n_windows_ == 0) {
    if (!quitting_ && prefs_misc().find_bool_def(pf_welcome_on_quit, true)) {
      if (!startup_wnd_.is_valid()) {
        show_startup_window(false);
      }
    } else {
      (void)post_message(msg_quit_requested);
    }
  } else if (quitting_) {
    // The quit stopped at a window that was busy (it closes once its work is
    // done, MainWindow::quit_requested()); the application asks no window
    // after one that said no, so the others are asked again now
    (void)post_message(msg_quit_requested);
  }
}

int32 Beezer::count_main_windows() const { return (int32)n_windows_; }

Messenger Beezer::window_for_path(const char* path) const {
  // Find a window that has the corresponding archive already open. We will try
  // as much as possible not to have 2 copies of the same archive running in 2
  // different windows
  auto found = window_paths_.find(path);
  if (found != window_paths_.end() && found->second.is_valid()) {
    return found->second;
  }

  return {};
}

Messenger Beezer::create_window(const char* path) {
  // Increment real window count
  n_windows_++;

  // Close startup window (NewGUI port: Haiku's version hid it and showed it
  // again later)
  if (startup_wnd_.is_valid()) {
    (void)startup_wnd_.send_message(msg_quit_requested);
    startup_wnd_ = Messenger();
  }

  auto window = std::make_unique<MainWindow>(
      new_window_rect_, window_mgr_.get(), recent_mgr_.get(),
      extract_mgr_.get(), rule_mgr_.get());
  if (path != nullptr) {
    window->load_settings_from_archive(path);
  } else {
    window->load_default_settings();  // in case of creating an archive
  }

  window->move_on_screen();
  window->show();
  auto messenger = Looper::run(std::move(window));
  if (!messenger) {
    n_windows_--;
    return {};
  }

  window_mgr_->add_window(*messenger, str(s_untitled));
  if (path != nullptr) {
    // NewGUI port: the window opens the archive on its own; if it cannot, it
    // closes (Haiku's version waited for its answer)
    window_paths_[path] = *messenger;
    Message msg(msg_open_requested);
    (void)msg.add_string(path_field, path);
    (void)messenger->send_message(msg);
  }

  return *messenger;
}

void Beezer::show_startup_window(bool startup) {
  auto startup_wnd =
      std::make_unique<StartupWindow>(recent_mgr_.get(), startup);
  if (!startup_wnd->wants_to_show()) {
    return;
  }

  startup_wnd->show();
  if (auto messenger = Looper::run(std::move(startup_wnd))) {
    startup_wnd_ = *messenger;
  }
}

void Beezer::show_open_panel() {
  if (open_file_panel_ == nullptr) {
    open_file_panel_ = std::make_unique<widgets::FilePanel>(
        widgets::FilePanelMode::open, Messenger(this),
        prefs_paths().get_string(pf_def_open_path, ""),
        widgets::NodeFlavor::file, true);
    open_file_panel_->set_title(str(s_open_panel_title));
  }

  (void)open_file_panel_->show();
}

void Beezer::show_create_panel() {
  // NewGUI port: the system's save dialog, with a filter for each archive type;
  // the name's extension tells the type (Haiku's panel had a menu of the types,
  // which set the extension)
  if (create_file_panel_ == nullptr) {
    create_file_panel_ = std::make_unique<widgets::FilePanel>(
        widgets::FilePanelMode::save, Messenger(this),
        prefs_paths().get_string(pf_def_open_path, ""),
        widgets::NodeFlavor::file, false,
        std::make_unique<Message>(msg_create_requested));
    create_file_panel_->set_title(str(s_create_panel_title));
    create_file_panel_->set_button_label(
        widgets::FilePanelButton::default_button, str(s_create));
    // A filter names the extension without its dot ("zip", "tar.gz"); SDL
    // refuses "*.zip", and the dialog did not open
    for (const auto& [type, extension] : archive_types_and_extensions()) {
      create_file_panel_->add_filter(
          type, extension.substr(extension.starts_with('.') ? 1 : 0));
    }
  }

  // The name starts with the default type's extension
  std::string name = str(s_untitled);
  (void)archive_type_for_new_name(name);
  create_file_panel_->set_save_text(name);
  (void)create_file_panel_->show();
}

void Beezer::create_archive(const Message* message) {
  const std::string directory(message->get_string("directory", ""));
  std::string name(message->get_string("name", ""));
  if (directory.empty() || name.empty()) {
    return;
  }

  const std::string type = archive_type_for_new_name(name);
  status_t result = 0;
  const std::unique_ptr<Archiver> ark(
      new_archiver(type.c_str(), true, &result));
  if (ark == nullptr || result == bzr_binary_missing) {
    return;
  }

  // The window makes its own archiver and asks for the files
  const Messenger window = register_window();
  Message create(msg_create_requested);
  (void)create.add_string("directory", directory);
  (void)create.add_string("name", name);
  (void)create.add_string(text_field, type);
  (void)window.send_message(create);
}

void Beezer::init_paths() {
  // NewGUI port: the settings live in the user's settings folder
  // (~/.config/Beezer under Linux), the documentation beside the program
  BPath settings_path;
  find_directory(B_USER_SETTINGS_DIRECTORY, &settings_path, true);
  BDirectory settings_dir(settings_path.Path());
  if (!settings_dir.Contains(settings_dir_name)) {
    settings_dir.CreateDirectory(settings_dir_name, nullptr);
  }

  settings_path.Append(settings_dir_name);
  settings_path_ = settings_path.Path();
  set_settings_directory(settings_path_.c_str());

  docs_path_ =
      (std::filesystem::path(image_directory()).parent_path() / doc_dir_name)
          .string();
}

void Beezer::init_prefs() {
  const char* dir = settings_path_.c_str();
  prefs_colors().init(dir, settings_colors);
  prefs_paths().init(dir, settings_paths);
  prefs_extract().init(dir, settings_extract);
  prefs_add().init(dir, settings_add);
  prefs_state().init(dir, settings_state);
  prefs_windows().init(dir, settings_windows);
  prefs_recent().init(dir, settings_recent);
  prefs_lang().init(dir, settings_lang);
  prefs_misc().init(dir, settings_misc);
  prefs_recent_archives().init(dir, settings_recent_archives);
  prefs_recent_extract().init(dir, settings_recent_extract);
  prefs_interface().init(dir, settings_interface);
  prefs_recent_splitfiles().init(dir, settings_recent_split_files);
  prefs_recent_splitdirs().init(dir, settings_recent_split_dirs);
}

void Beezer::close_prefs() {
  // NewGUI port: the settings are written here, while everything lives. Haiku's
  // version left that to the destructors of the global Preferences, after
  // main(); on Linux they write through the storage kit's statics (HaikuKits'
  // libroot), which may be destroyed by then: the settings came out of freed
  // memory, and the program crashed or hung as it ended. Run() has ended every
  // window and looper, so nothing changes them any more.
  prefs_colors().close();
  prefs_paths().close();
  prefs_extract().close();
  prefs_add().close();
  prefs_state().close();
  prefs_windows().close();
  prefs_recent().close();
  prefs_lang().close();
  prefs_misc().close();
  prefs_recent_archives().close();
  prefs_recent_extract().close();
  prefs_interface().close();
  prefs_recent_splitfiles().close();
  prefs_recent_splitdirs().close();
}

}  // namespace beezer_app
