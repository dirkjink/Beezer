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

#include <libbeezer/newgui.hpp>
#include <libngui/application.hpp>
#include <libngui/messenger.hpp>

#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace beezer_app {

class BitmapPool;
class RecentMgr;
class RuleMgr;
class WindowMgr;

// NewGUI port: the application. It knows its windows by their messengers
// (NewGUI has no pointers to windows of other threads) and the archives by
// their paths. A new archive's type comes from the name chosen in the save
// dialog (the system's dialog has no menu of types). Not ported: the Tracker
// add-on window and registering the file types (Haiku's MIME database).
class Beezer : public Application {
 public:
  Beezer(int argc = 0, char** argv = nullptr);
  ~Beezer() override;
  Beezer(const Beezer&) = delete;
  Beezer& operator=(const Beezer&) = delete;
  Beezer(Beezer&&) = delete;
  Beezer& operator=(Beezer&&) = delete;

  // Inherited hooks
  void message_received(Message* message) override;
  void refs_received(Message* message) override;
  void argv_received(std::span<const std::string> arguments) override;
  void ready_to_run() override;
  bool quit_requested() override;

  // Additional hooks
  Messenger register_window(const char* path = nullptr);
  void un_register_window();
  std::int32_t count_main_windows() const;
  Messenger window_for_path(const char* path) const;

 private:
  // The handlers of message_received()'s messages
  void on_edit_preferences();
  void on_tools_file_splitter(Message* message);
  void on_launch_tracker_addon(Message* message);
  void on_close_addon();
  void on_tools_file_joiner();
  void on_file_about();
  void on_ngui(Message* message);
  void on_close_startup();
  void on_file_help();

  // Private members
  void init_paths();
  void init_prefs();
  static void close_prefs();
  Messenger create_window(const char* path);
  void show_startup_window(bool startup);
  void show_open_panel();
  void show_create_panel();
  void create_archive(const Message* message);
  void open_paths(const Message* message, const char* field);
  void show_add_on_window(const std::vector<std::string>& paths);

  Messenger about_wnd_, startup_wnd_, prefs_wnd_, split_wnd_, join_wnd_,
      add_on_wnd_;
  std::uint32_t n_windows_{0L};
  bool quitting_{false};
  gfx::Rect default_window_rect_{}, new_window_rect_{};
  std::string settings_path_, docs_path_;
  std::unique_ptr<widgets::FilePanel> open_file_panel_, create_file_panel_;
  std::unique_ptr<BitmapPool> bitmap_pool_;
  std::unique_ptr<WindowMgr> window_mgr_;
  std::unique_ptr<RecentMgr> recent_mgr_, extract_mgr_, split_files_mgr_,
      split_dirs_mgr_;
  std::unique_ptr<RuleMgr> rule_mgr_;
  std::map<std::string, Messenger> window_paths_;
};

}  // namespace beezer_app
