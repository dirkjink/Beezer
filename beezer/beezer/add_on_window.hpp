/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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
#include <string>
#include <vector>

class BDirectory;

namespace beezer {
class Archiver;
}  // namespace beezer

namespace beezer_app {

class BarberPole;
class BeezerStringView;
class BevelView;

constexpr uint32 msg_close_addon = 'adtx';
constexpr uint32 msg_filename_changed = 'fnch';

// QuickCreate: an archive of the files given, in their folder. Haiku's Tracker
// add-on launched it with the selected files; under Linux "beezer --create
// <files>" does (Beezer::argv_received()). Without files it waits for files
// dropped on it.
//
// NewGUI port: the caller shows it and hands it to Looper::run(); the
// application hears of its end in the destructor. The window makes its archiver
// itself (Haiku's version had ArchiveRep for it), the thread gets copies of
// what it needs and answers with a message. Files from several folders are
// added relative to the folder they have in common (the Tracker's selection was
// always in one folder).
class AddOnWindow : public Window {
 public:
  explicit AddOnWindow(const std::vector<std::string>& paths);
  ~AddOnWindow() override;
  AddOnWindow(const AddOnWindow&) = delete;
  AddOnWindow& operator=(const AddOnWindow&) = delete;
  AddOnWindow(AddOnWindow&&) = delete;
  AddOnWindow& operator=(AddOnWindow&&) = delete;

  // Inherited hooks
  bool quit_requested() override;
  void message_received(Message* message) override;

  // The archive the window will create
  std::string archive_path() const;

 private:
  // Private hooks
  bool replace_extension_with(const char* new_ext);
  void update_status(const char* text);
  void validate_data();
  void create_archiver_and_menus();
  void enable_controls(bool enable);
  void set_paths(const std::vector<std::string>& paths);
  void start_creating();
  void create_done(const Message* message);

  // Thread functions
  static int32 creator(void* arg);

  // Private members
  BevelView *back_view_, *back_view_main_, *back_view_alt_{nullptr}, *add_view_;
  widgets::TextField *file_name_, *password_;
  widgets::MenuField *ark_type_field_, *ark_settings_menu_field_{nullptr};
  widgets::PopUpMenu* ark_type_pop_up_;
  std::vector<std::pair<std::string, std::string>> ark_types_;
  widgets::Button *help_btn_, *create_btn_;
  BeezerStringView* status_str_;
  widgets::Label* adding_file_str_;
  BarberPole* barber_pole_;
  BString archive_dir_path_;
  std::unique_ptr<Archiver> archiver_;
  BDirectory* temp_dir_{nullptr};
  BString temp_dir_path_;
  std::vector<std::string> paths_;

  bool ready_mode_{true}, in_progress_{false}, quit_now_{false};
  volatile bool cancel_{false};
  float str_width_of_ark_types_{0};
};

}  // namespace beezer_app
