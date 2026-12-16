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

#include <Directory.h>
#include <Entry.h>
#include <String.h>
#include <libbeezer/newgui.hpp>
#include <libngui/window.hpp>

#include <memory>

namespace beezer_app {

class BeezerStringView;
class BevelView;
class RecentMgr;
class SelectDirPanel;

// NewGUI port: the caller shows it and hands it to Looper::run(). The thread
// gets copies of what it needs and answers with a message; the self-joining
// "executable" is a shell script (Haiku's version copied its JoinerStub program
// beside the pieces). The window shows the progress without Haiku's animation;
// its height stays fixed (NewGUI has no B_NOT_V_RESIZABLE, the size limits keep
// it).
class FileSplitterWindow : public Window {
 public:
  // The window's messages (two windows share some of the codes)
  static constexpr uint32 msg_split_now = 'splt';
  static constexpr uint32 msg_select_split_file = 'file';
  static constexpr uint32 msg_select_split_folder = 'fold';
  static constexpr uint32 msg_split_file_selected = 'fise';
  static constexpr uint32 msg_split_folder_selected = 'flse';
  static constexpr uint32 msg_custom_size = 'cuss';
  static constexpr uint32 msg_predefined_size = 'pres';
  static constexpr uint32 msg_update_data = 'updd';
  static constexpr uint32 msg_operation_complete = 'opcc';
  static constexpr uint32 msg_separator_changed = 'spch';

  FileSplitterWindow(RecentMgr* files, RecentMgr* dirs);
  ~FileSplitterWindow() override;
  FileSplitterWindow(const FileSplitterWindow&) = delete;
  FileSplitterWindow& operator=(const FileSplitterWindow&) = delete;
  FileSplitterWindow(FileSplitterWindow&&) = delete;
  FileSplitterWindow& operator=(FileSplitterWindow&&) = delete;

  // Inherited hooks
  void message_received(Message* message) override;
  bool quit_requested() override;

 private:
  // The handlers of message_received()'s messages
  void on_split_now();
  void on_answer_force_close(Message* message);
  void on_operation_complete(Message* message);
  void on_select_split_file();
  void on_split_file_selected(Message* message);
  void on_select_split_folder();
  void on_split_folder_selected(Message* message);
  void on_simple_data(Message* message);

  // Private hooks
  void toggle_window_height(bool expand);
  void update_data();
  // The parts of update_data(): the piece size the user chose, in bytes (<= 0
  // if none or invalid), and the number of pieces of a file of size bytes
  [[nodiscard]] int64 chosen_fragment_size() const;
  void show_pieces(off_t size, int64 fragment_size);
  void update_recent_menus();
  void create_self_joiner();

  // Thread functions
  static int32 splitter(void* arg);

  // Private members
  BevelView *back_view_, *inner_view_;
  widgets::Menu *file_menu_, *folder_menu_;
  widgets::MenuField *file_field_, *folder_field_, *size_field_, *prefix_field_;
  widgets::PopUpMenu *size_pop_up_, *prefix_pop_up_;
  widgets::TextField *file_path_view_, *folder_path_view_, *custom_size_view_,
      *separator_view_;
  widgets::Button *select_file_btn_{}, *select_folder_btn_{}, *split_btn_;
  widgets::Label *desc_str_, *desc_str2_, *size_str_;
  BeezerStringView* pieces_str_;
  widgets::CheckBox *create_chk_, *open_dir_chk_, *close_chk_;
  widgets::StatusBar* status_bar_;
  std::unique_ptr<SelectDirPanel> dir_panel_;
  std::unique_ptr<widgets::FilePanel> file_panel_;
  float hide_progress_, show_progress_, min_width_;
  BEntry file_entry_;
  BDirectory dest_dir_;
  BString first_chunk_name_;
  uint64 fragment_size_{0};
  uint16 fragment_count_{0};
  BString sep_string_;
  volatile bool cancel_{false};
  bool split_in_progress_{false}, quit_now_{false};
  RecentMgr *recent_split_files_, *recent_split_dirs_;
};

}  // namespace beezer_app
