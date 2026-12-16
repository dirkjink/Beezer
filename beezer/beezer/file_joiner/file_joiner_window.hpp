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

#include <String.h>
#include <libbeezer/newgui.hpp>
#include <libngui/window.hpp>

#include <memory>

namespace beezer_app {

class BeezerStringView;
class BevelView;
class RecentMgr;
class SelectDirPanel;

// NewGUI port: the caller shows it and hands it to Looper::run(). The threads
// get copies of what they need and answer with messages; the window shows the
// progress without Haiku's animation.
class FileJoinerWindow : public Window {
 public:
  // The window's messages (two windows share some of the codes)
  static constexpr uint32 msg_select_join_file = 'sljf';
  static constexpr uint32 msg_select_join_folder = 'sldr';
  static constexpr uint32 msg_join_file_selected = 'jfsl';
  static constexpr uint32 msg_join_folder_selected = 'jfsd';
  static constexpr uint32 msg_update_data = 'updd';
  static constexpr uint32 msg_separator_changed = 'spch';
  static constexpr uint32 msg_calc_complete = 'calc';
  static constexpr uint32 msg_refresh_info = 'reff';
  static constexpr uint32 msg_join_now = 'join';
  static constexpr uint32 msg_operation_complete = 'opcc';

  FileJoinerWindow(RecentMgr* dirs);
  ~FileJoinerWindow() override;
  FileJoinerWindow(const FileJoinerWindow&) = delete;
  FileJoinerWindow& operator=(const FileJoinerWindow&) = delete;
  FileJoinerWindow(FileJoinerWindow&&) = delete;
  FileJoinerWindow& operator=(FileJoinerWindow&&) = delete;

  // Inherited hooks
  bool quit_requested() override;
  void message_received(Message* message) override;

 private:
  // The handlers of message_received()'s messages
  void on_join_now();
  void on_answer_force_close(Message* message);
  void on_select_join_file();
  void on_join_file_selected(Message* message);
  void on_select_join_folder();
  void on_join_folder_selected(Message* message);
  void on_calc_complete(Message* message);
  void on_separator_changed();
  void on_operation_complete(Message* message);

  // Private threads
  static int32 calcsize(void* arg);
  static int32 joiner(void* arg);

  // Private hooks
  void update_data();
  void update_recent_menus();
  void refresh_info();
  static void delete_chunks(const char* first_chunk_path_str,
                            const char* separator);
  void toggle_window_height(bool expand);

  // Private members
  BevelView *back_view_, *inner_view_;
  widgets::Label *desc_str_, *desc_str2_, *size_str_;
  BeezerStringView* pieces_str_;
  widgets::TextField *file_path_view_, *folder_path_view_, *separator_view_;
  widgets::Menu* folder_menu_;
  widgets::MenuField* folder_field_;
  widgets::Button *select_file_btn_, *select_folder_btn_, *join_btn_,
      *refresh_btn_;
  std::unique_ptr<widgets::FilePanel> file_panel_;
  std::unique_ptr<SelectDirPanel> dir_panel_;
  widgets::CheckBox *open_chk_, *delete_chk_, *close_chk_;
  bool join_in_progress_{false}, quit_now_{false};
  int32 calc_generation_{0};
  volatile bool cancel_{false};
  BString separator_str_, chunk_path_str_, dir_path_str_;
  int32 no_of_pieces_{0};
  off_t total_size_{0};
  widgets::StatusBar* status_bar_;
  float hide_progress_, show_progress_, min_width_;
  RecentMgr* recent_split_dirs_;  // yes split is used for both !
};

}  // namespace beezer_app
