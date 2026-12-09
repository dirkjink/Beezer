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

#include <beezer/file_joiner/file_joiner_window.hpp>

#include <beezer/beezer_string_view.hpp>
#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/file_joiner/joiner.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/local_utils.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/select_dir_panel.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <OS.h>
#include <Path.h>
#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Control.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

#include <fcntl.h>

namespace beezer_app {

namespace {

const uint32 msg_answer_force_close = 'afcl';

// B_FOLLOW_LEFT_RIGHT and B_FOLLOW_RIGHT (with B_FOLLOW_TOP)
constexpr BResizingMode follow_left_right = {
    .horizontal = BHorizontalFollow::LeftRight,
    .vertical = BVerticalFollow::Top};
constexpr BResizingMode follow_right = {.horizontal = BHorizontalFollow::Right,
                                        .vertical = BVerticalFollow::Top};

}  // namespace

FileJoinerWindow::FileJoinerWindow(RecentMgr* dirs)
    : BWindow(gfx::Rect{.x0 = 10, .y0 = 10, .x1 = 521, .y1 = 301},
              str(s_file_joiner_title), BWindowLook::Titled,
              BWindowFeel::Normal, BWindowFlag::NotZoomable),

      recent_split_dirs_(dirs) {
  const gfx::Rect bounds = Bounds();
  auto back_view =
      std::make_unique<BevelView>(bounds, "FileJoinerWindow:BackView",
                                  bt_outset, kFollowAll, BViewFlag::WillDraw);
  back_view_ = back_view.get();
  back_view_->SetViewColor(background_color);
  AddChild(std::move(back_view));

  FontHeight fnt_ht{};
  BFont::Plain().GetHeight(&fnt_ht);
  const float norm_font_height =
      fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading + 2.0F;
  BFont::Bold().GetHeight(&fnt_ht);
  const float total_font_height =
      fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading + 2.0F;
  auto add = [](BView* parent, auto view) {
    auto* raw = view.get();
    parent->AddChild(std::move(view));
    return raw;
  };

  // The picture and the description
  const SharedBitmap join_bmp =
      BitmapPool::load_app_vector("Img:FileJoiner", 32, 32);
  const float bmp_size = 32;
  add(back_view_, std::make_unique<BevelView>(
                      gfx::Rect{.x0 = -1,
                                .y0 = bmp_size + (4 * ui_margin),
                                .x1 = bounds.x1,
                                .y1 = bmp_size + (4 * ui_margin) + 2},
                      "FileJoinerWindow:SepView1", bt_inset, follow_left_right,
                      BViewFlag::WillDraw));
  auto* join_bmp_view =
      add(back_view_, std::make_unique<StaticBitmapView>(
                          gfx::Rect{.x0 = ui_margin * 5,
                                    .y0 = ui_margin * 2,
                                    .x1 = bmp_size + (ui_margin * 5),
                                    .y1 = bmp_size + (ui_margin * 2)},
                          "FileJoinerWindow:splitBmpView", join_bmp));
  const gfx::Rect bmp_frame = join_bmp_view->Frame();
  const float description_top =
      bmp_frame.y0 + (bmp_frame.Height() / 2) - norm_font_height;
  desc_str_ =
      add(back_view_, std::make_unique<BStringView>(
                          gfx::Rect{.x0 = bmp_frame.x1 + (ui_margin * 3),
                                    .y0 = description_top,
                                    .x1 = bounds.x1 - 1,
                                    .y1 = description_top + total_font_height},
                          "FileJoinerWindow:DescStr", str(s_file_joiner_desc)));
  desc_str_->ResizeToPreferred();
  desc_str2_ = add(back_view_,
                   std::make_unique<BStringView>(
                       gfx::Rect{.x0 = desc_str_->Frame().x0,
                                 .y0 = desc_str_->Frame().y1 + 1,
                                 .x1 = bounds.x1 - 1,
                                 .y1 = desc_str_->Frame().y1 + 2},
                       "FileJoinerWindow:DescStr2", str(s_file_joiner_desc2)));
  desc_str2_->ResizeToPreferred();

  // The inner part: the first piece, the folder, the separator, the options
  const float inner_top = bmp_size + (4 * ui_margin) + 2 + ui_margin;
  inner_view_ = add(back_view_, std::make_unique<BevelView>(
                                    gfx::Rect{.x0 = ui_margin,
                                              .y0 = inner_top,
                                              .x1 = bounds.x1 - ui_margin,
                                              .y1 = bounds.y1 - ui_margin},
                                    "FileJoinerWindow:InnerView", bt_no_bevel,
                                    follow_left_right, BViewFlag::WillDraw));
  const float inner_width = inner_view_->Frame().Width();
  const float path_right = inner_width - (2 * ui_margin) - button_width;
  BString button_text = str(s_prefs_paths_select);
  button_text << "...";

  auto folder_menu = std::make_unique<BMenu>(str(s_folder_for_joined_file));
  folder_menu_ = folder_menu.get();
  float divider =
      ui_margin + inner_view_->StringWidth(str(s_folder_for_joined_file)) + 36;
  for (const char* text : {str(s_first_file_to_join), str(s_split_separator),
                           str(s_number_of_pieces)}) {
    divider = std::max(divider, ui_margin + inner_view_->StringWidth(text) + 8);
  }

  file_path_view_ = add(inner_view_, std::make_unique<BTextControl>(
                                         gfx::Rect{.x0 = ui_margin,
                                                   .y0 = ui_margin,
                                                   .x1 = path_right,
                                                   .y1 = ui_margin + 1},
                                         "FileJoinerWindow:FilePathView",
                                         str(s_first_file_to_join), "", nullptr,
                                         follow_left_right));
  file_path_view_->SetDivider(divider);
  file_path_view_->SetModificationMessage(
      std::make_unique<BMessage>(M_UPDATE_DATA));
  const gfx::Rect file_frame = file_path_view_->Frame();
  select_file_btn_ =
      add(inner_view_,
          std::make_unique<BButton>(
              gfx::Rect{.x0 = inner_width - ui_margin - button_width,
                        .y0 = file_frame.y0 - 4,
                        .x1 = inner_width - ui_margin,
                        .y1 = file_frame.y0 - 4 + button_height},
              "FileJoinerWindow:SelectFileBtn", button_text.String(),
              std::make_unique<BMessage>(M_SELECT_JOIN_FILE), follow_right));

  const float folder_top = file_frame.y1 + ui_margin;
  folder_field_ = add(
      inner_view_, std::make_unique<BMenuField>(gfx::Rect{.x0 = ui_margin,
                                                          .y0 = folder_top,
                                                          .x1 = divider,
                                                          .y1 = folder_top + 1},
                                                "FileJoinerWindow:FolderField",
                                                "", std::move(folder_menu)));
  folder_field_->SetDivider(0);
  folder_field_->ResizeToPreferred();
  folder_path_view_ = add(
      inner_view_,
      std::make_unique<BTextControl>(gfx::Rect{.x0 = ui_margin + divider + 1,
                                               .y0 = folder_top + 2,
                                               .x1 = path_right,
                                               .y1 = folder_top + 3},
                                     "FileJoinerWindow:FolderPathView", "", "",
                                     nullptr, follow_left_right));
  folder_path_view_->SetDivider(0);
  folder_path_view_->SetModificationMessage(
      std::make_unique<BMessage>(M_UPDATE_DATA));
  const gfx::Rect folder_frame = folder_path_view_->Frame();
  select_folder_btn_ =
      add(inner_view_,
          std::make_unique<BButton>(
              gfx::Rect{.x0 = inner_width - ui_margin - button_width,
                        .y0 = folder_frame.y0 - 4,
                        .x1 = inner_width - ui_margin,
                        .y1 = folder_frame.y0 - 4 + button_height},
              "FileJoinerWindow:SelectFolderBtn", button_text.String(),
              std::make_unique<BMessage>(M_SELECT_JOIN_FOLDER), follow_right));

  const float sep_top =
      std::max(folder_frame.y1, folder_field_->Frame().y1) + ui_margin + 2;
  separator_view_ = add(
      inner_view_,
      std::make_unique<BTextControl>(gfx::Rect{.x0 = ui_margin,
                                               .y0 = sep_top,
                                               .x1 = ui_margin + divider + 50,
                                               .y1 = sep_top + 1},
                                     "FileJoinerWindow:SeparatorView",
                                     str(s_split_separator), "_", nullptr));
  separator_view_->SetDivider(divider + 1);
  separator_view_->TextView()->SetMaxBytes(128);
  for (const char character : {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
                               ':', '/', '\\', '*', '?'}) {
    separator_view_->TextView()->DisallowChar(static_cast<uint8>(character));
  }
  separator_view_->SetModificationMessage(
      std::make_unique<BMessage>(M_SEPARATOR_CHANGED));

  // The options, right of a line
  const gfx::Rect sep_frame = separator_view_->Frame();
  float line_left = sep_frame.x1 + (4 * ui_margin) + 2;
  auto* sep_view2 = add(inner_view_, std::make_unique<BevelView>(
                                         gfx::Rect{.x0 = line_left,
                                                   .y0 = sep_frame.y0 - 2,
                                                   .x1 = line_left + 2,
                                                   .y1 = sep_frame.y0 - 1},
                                         "FileJoinerWindow:sepView2", bt_inset,
                                         kFollowLeftTop, BViewFlag::WillDraw));
  float top = sep_frame.y0;
  auto check_box = [&](const char* name, const char* label, bool on) {
    auto box = std::make_unique<BCheckBox>(
        gfx::Rect{.x0 = line_left + (3 * ui_margin),
                  .y0 = top,
                  .x1 = line_left + (3 * ui_margin) + 1,
                  .y1 = top + 1},
        name, label, nullptr);
    box->ResizeToPreferred();
    box->SetValue(on ? kControlOn : kControlOff);
    top = box->Frame().y1 + 1;
    return add(inner_view_, std::move(box));
  };
  open_chk_ =
      check_box("FileJoinerwindow:OpenChk", str(s_open_dir_after_join), true);
  close_chk_ =
      check_box("FileJoinerWindow:CloseChk", str(s_close_after_join), true);
  delete_chk_ =
      check_box("FileJoinerWindow:DeleteChk", str(s_delete_after_join), false);
  sep_view2->ResizeTo(2, delete_chk_->Frame().y1 + 2 - sep_view2->Frame().y0);
  inner_view_->ResizeTo(inner_width, delete_chk_->Frame().y1 + ui_margin);
  const float inner_bottom = inner_view_->Frame().y1;

  // The number of pieces and the size of the joined file
  add(back_view_,
      std::make_unique<BevelView>(gfx::Rect{.x0 = -1,
                                            .y0 = inner_bottom + ui_margin + 1,
                                            .x1 = bounds.x1,
                                            .y1 = inner_bottom + ui_margin + 3},
                                  "FileJoinerWindow:SepView3", bt_inset,
                                  follow_left_right, BViewFlag::WillDraw));
  const float info_top = inner_bottom + (3 * ui_margin) + 3;
  auto* no_pieces_str = add(
      back_view_, std::make_unique<BStringView>(
                      gfx::Rect{.x0 = 2 * ui_margin,
                                .y0 = info_top,
                                .x1 = (2 * ui_margin) + 1,
                                .y1 = info_top + 1},
                      "FileJoinerWindow:noPiecesStr", str(s_number_of_pieces)));
  no_pieces_str->ResizeToPreferred();
  const float value_left = inner_view_->Frame().x0 + divider + 1 + ui_margin;
  pieces_str_ =
      add(back_view_, std::make_unique<BeezerStringView>(
                          gfx::Rect{.x0 = value_left - 3,
                                    .y0 = no_pieces_str->Frame().y0,
                                    .x1 = value_left + 120,
                                    .y1 = no_pieces_str->Frame().y1 + 1},
                          "FileJoinerWindow:PiecesStr", "-"));
  pieces_str_->SetViewColor(background_color);
  const float size_top = no_pieces_str->Frame().y1 + ui_margin - 1;
  auto* size_str = add(
      back_view_, std::make_unique<BStringView>(
                      gfx::Rect{.x0 = no_pieces_str->Frame().x0,
                                .y0 = size_top,
                                .x1 = no_pieces_str->Frame().x0 + 1,
                                .y1 = size_top + 1},
                      "FileJoinerWindow:SizeLabel", str(s_joint_file_size)));
  size_str->ResizeToPreferred();
  size_str_ = add(back_view_, std::make_unique<BStringView>(
                                  gfx::Rect{.x0 = value_left,
                                            .y0 = size_str->Frame().y0,
                                            .x1 = value_left + 160,
                                            .y1 = size_str->Frame().y1},
                                  "FileJoinerWindow:SizeStr", "-"));

  const float button_top = no_pieces_str->Frame().y0 + ui_margin;
  refresh_btn_ =
      add(back_view_,
          std::make_unique<BButton>(
              gfx::Rect{.x0 = value_left + 170,
                        .y0 = button_top,
                        .x1 = value_left + 170 + button_width + ui_margin,
                        .y1 = button_top + button_height},
              "FileJoinerWindow:RefreshBtn", str(s_refresh_info),
              std::make_unique<BMessage>(M_REFRESH_INFO)));
  refresh_btn_->SetEnabled(false);
  join_btn_ =
      add(back_view_,
          std::make_unique<BButton>(
              gfx::Rect{.x0 = bounds.x1 - (2 * ui_margin) - button_width - 3,
                        .y0 = button_top,
                        .x1 = bounds.x1 - (2 * ui_margin) - 3,
                        .y1 = button_top + button_height},
              "FileJoinerWindow:JoinBtn", str(s_join),
              std::make_unique<BMessage>(M_JOIN_NOW), follow_right));
  SetDefaultButton(join_btn_);
  join_btn_->SetEnabled(false);

  const float line_top =
      std::max(size_str_->Frame().y1, join_btn_->Frame().y1) + ui_margin;
  add(back_view_,
      std::make_unique<BevelView>(
          gfx::Rect{
              .x0 = -1, .y0 = line_top, .x1 = bounds.x1, .y1 = line_top + 2},
          "FileJoinerWindow:SepView4", bt_inset, follow_left_right,
          BViewFlag::WillDraw));
  const float status_top = line_top + (2 * ui_margin) + 3;
  status_bar_ = add(back_view_, std::make_unique<BStatusBar>(
                                    gfx::Rect{.x0 = 3 * ui_margin,
                                              .y0 = status_top,
                                              .x1 = bounds.x1 - (3 * ui_margin),
                                              .y1 = status_top + 1},
                                    "FileJoinerWindow:StatusBar"));
  status_bar_->ResizeToPreferred();
  status_bar_->SetResizingMode(follow_left_right);
  status_bar_->ResizeTo(bounds.x1 - (6 * ui_margin),
                        status_bar_->Frame().Height());
  status_bar_->SetBarHeight(progressbar_height);
  status_bar_->SetBarColor(progress_color);

  hide_progress_ = line_top + ui_margin;
  show_progress_ = status_bar_->Frame().y1 + ui_margin;

  // Calculate minimum width of window dynamically
  float max_width = std::max({inner_view_->Frame().x0 + open_chk_->Frame().x1,
                              inner_view_->Frame().x0 + delete_chk_->Frame().x1,
                              desc_str2_->Frame().x1, desc_str_->Frame().x1});
  max_width += 2 * ui_margin;
  min_width_ = std::max(max_width, 520.0F);
  toggle_window_height(false);
  if (Frame().Width() < min_width_) {
    ResizeTo(min_width_, Frame().Height());
  }

  // Center window on-screen
  CenterOnScreen();

  // Set focus control
  file_path_view_->MakeFocus(true);
  update_recent_menus();
}

FileJoinerWindow::~FileJoinerWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it)
  (void)AppMessenger().SendMessage(msg_close_file_joiner);
}

bool FileJoinerWindow::QuitRequested() {
  // NewGUI port: the question does not wait; the window closes when the join is
  // done (or canceled)
  if (join_in_progress_) {
    if (!quit_now_) {
      auto alert = std::make_unique<BAlert>(
          "Quit", str(s_force_join_close_warning), str(s_dont_force_close),
          str(s_force_close), "", BButtonWidth::AsUsual, BAlertType::Warning);
      alert->SetShortcut(0L, keys::kEscape);
      (void)BAlert::Go(std::move(alert),
                       std::make_unique<BInvoker>(
                           std::make_unique<BMessage>(msg_answer_force_close),
                           BMessenger(this)));
      quit_now_ = true;
    }
    return false;
  }

  // a calculation still running only answers a window that is gone
  cancel_ = true;
  return BWindow::QuitRequested();
}

void FileJoinerWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case M_JOIN_NOW: {
      on_join_now();
      break;
    }

    case msg_answer_force_close: {
      on_answer_force_close(message);
      break;
    }

    case M_SELECT_JOIN_FILE: {
      on_select_join_file();
      break;
    }

    case M_JOIN_FILE_SELECTED:
    case kSimpleData: {
      on_join_file_selected(message);
      break;
    }

    case M_SELECT_JOIN_FOLDER: {
      on_select_join_folder();
      break;
    }

    case M_JOIN_FOLDER_SELECTED: {
      on_join_folder_selected(message);
      break;
    }

    case msg_recent_split_dir: {
      folder_path_view_->SetText(
          message->GetString(recent_split_dir_field, ""));
      update_data();
      break;
    }

    case M_UPDATE_DATA: {
      update_data();
      break;
    }

    case M_REFRESH_INFO: {
      refresh_info();
      break;
    }

    case M_CALC_COMPLETE: {
      on_calc_complete(message);
      break;
    }

    case M_SEPARATOR_CHANGED: {
      on_separator_changed();
      break;
    }

    case BZR_UPDATE_PROGRESS: {
      const float delta = message->GetFloat("delta", 0);
      const int percent =
          (int)std::ceil(100 * ((status_bar_->CurrentValue() + delta) /
                                status_bar_->MaxValue()));
      BString percent_str;
      percent_str << percent << "%";
      BString text = str(s_joining_file);
      text << " " << std::string(message->GetString("text", "")).c_str();
      status_bar_->Update(delta, std::string_view(text.String()),
                          std::string_view(percent_str.String()));
      (void)message->SendReply(BMessage('DUMB'));
      break;
    }

    case M_OPERATION_COMPLETE: {
      on_operation_complete(message);
      break;
    }

    case msg_switch_window: {
      // NewGUI port: the application asks it to come to the front
      Activate(true);
      break;
    }

    default:
      BWindow::MessageReceived(message);
      break;
  }
}

void FileJoinerWindow::on_join_now() {
  if (!join_in_progress_) {
    update_data();
    toggle_window_height(true);
    cancel_ = false;
    auto* data = new BMessage('join');
    (void)data->AddString("chunk", chunk_path_str_.String());
    (void)data->AddString("folder", dir_path_str_.String());
    (void)data->AddString("separator", separator_str_.String());
    (void)data->AddPointer("cancel", (const void*)&cancel_);
    (void)data->AddMessenger("window", BMessenger(this));
    const thread_id thread =
        spawn_thread(joiner, "_joiner", B_NORMAL_PRIORITY, (void*)data);
    if (thread < 0) {
      delete data;
      return;
    }
    resume_thread(thread);
    join_btn_->SetLabel(str(s_cancel));
    join_in_progress_ = true;
    SetDefaultButton(nullptr);
  } else {
    cancel_ = true;
    join_btn_->SetEnabled(false);
  }
}

void FileJoinerWindow::on_answer_force_close(BMessage* message) {
  if (message->GetInt32("which", 0) == 1L && join_in_progress_) {
    cancel_ = true;
    join_btn_->SetEnabled(false);
  } else if (!join_in_progress_) {
    (void)PostMessage(kQuitRequested);
  }
}

void FileJoinerWindow::on_select_join_file() {
  if (file_panel_ == nullptr) {
    file_panel_ = std::make_unique<BFilePanel>(
        BFilePanelMode::Open, BMessenger(this), std::string_view(),
        BNodeFlavor::File, false,
        std::make_unique<BMessage>(M_JOIN_FILE_SELECTED));
    file_panel_->SetTitle(str(s_join_file_select_title));
  }
  (void)file_panel_->Show();
}

void FileJoinerWindow::on_join_file_selected(BMessage* message) {
  // Also handle drag 'n drop (NewGUI: the paths in "paths")
  const BEntry entry(std::string(message->GetString("paths", "")).c_str(),
                     true);
  BPath file_path;
  if (entry.GetPath(&file_path) != B_OK) {
    return;
  }
  file_path_view_->SetText(file_path.Path());
  file_path.GetParent(&file_path);
  folder_path_view_->SetText(file_path.Path());
  update_data();
  refresh_info();
}

void FileJoinerWindow::on_select_join_folder() {
  if (dir_panel_ == nullptr) {
    dir_panel_ = std::make_unique<SelectDirPanel>(
        BMessenger(this), std::string_view(),
        std::make_unique<BMessage>(M_JOIN_FOLDER_SELECTED));
    dir_panel_->SetButtonLabel(BFilePanelButton::Default,
                               str(s_split_folder_select));
    dir_panel_->SetTitle(str(s_join_folder_select_title));
  }
  (void)dir_panel_->Show();
}

void FileJoinerWindow::on_join_folder_selected(BMessage* message) {
  const std::string path(message->GetString("paths", ""));
  if (path.empty()) {
    return;
  }
  folder_path_view_->SetText(path);
  update_data();
  // No need to call refresh info when output file folder is selected
}

void FileJoinerWindow::on_calc_complete(BMessage* message) {
  // only the last calculation counts
  if (message->GetInt32("generation", -1) != calc_generation_) {
    return;
  }

  no_of_pieces_ = message->GetInt32(count_field, 0);
  total_size_ = message->GetInt64(size_field, 0);
  size_str_->SetText(locale_string_from_bytes(total_size_).String());
  BString count_str;
  count_str << no_of_pieces_;
  pieces_str_->set_text(count_str.String());
  update_data();
}

void FileJoinerWindow::on_separator_changed() {
  separator_str_ = std::string(separator_view_->Text()).c_str();
  if (separator_str_.Length() > 0) {
    refresh_info();
  }
}

void FileJoinerWindow::on_operation_complete(BMessage* message) {
  join_in_progress_ = false;
  join_btn_->SetEnabled(true);
  SetDefaultButton(join_btn_);
  const status_t result = message->GetInt32(result_field, BZR_ERROR);
  toggle_window_height(false);
  status_bar_->Reset();

  std::unique_ptr<BAlert> alert;
  if (result == BZR_DONE) {
    alert =
        std::make_unique<BAlert>("Done", str(s_join_success), str(s_ok), "", "",
                                 BButtonWidth::AsUsual, BAlertType::Info);
  } else if (result == BZR_CANCEL) {
    alert = std::make_unique<BAlert>("Cancel", str(s_join_cancel), str(s_ok),
                                     "", "", BButtonWidth::AsUsual,
                                     BAlertType::Warning);
  } else {
    alert =
        std::make_unique<BAlert>("Error", str(s_join_error), str(s_ok), "", "",
                                 BButtonWidth::AsUsual, BAlertType::Stop);
  }

  // In case of no-errors with input files and output dirs, save them to
  // recent lists
  if (result == BZR_DONE || result == BZR_CANCEL) {
    recent_split_dirs_->add_path(dir_path_str_.String());
    update_recent_menus();
  }

  // Find and delete source files if needed and only if the join operation
  // was successful!
  if (result == BZR_DONE && delete_chk_->Value() == kControlOn) {
    delete_chunks(chunk_path_str_.String(), separator_str_.String());
  }

  // Disable buttons as needed, etc. after pieces are deleted etc it will be
  // disabled or else enabled
  refresh_info();
  update_data();
  join_btn_->SetLabel(str(s_join));
  alert->SetShortcut(0L, keys::kEscape);
  (void)BAlert::Go(std::move(alert));

  if (open_chk_->Value() == kControlOn) {
    open_folder(dir_path_str_.String());
  }

  if (quit_now_ || (result == BZR_DONE && close_chk_->Value() == kControlOn)) {
    (void)PostMessage(kQuitRequested);
  }
}

void FileJoinerWindow::update_recent_menus() {
  recent_split_dirs_->update_menu(folder_menu_, recent_split_dir_field,
                                  BMessenger());
}

void FileJoinerWindow::update_data() {
  const std::string source_path(file_path_view_->Text());
  const std::string folder_path(folder_path_view_->Text());
  const BEntry source_entry(source_path.c_str(), true);
  separator_view_->SetEnabled(source_entry.IsFile());
  const BEntry output_dir(folder_path.c_str(), false);
  chunk_path_str_ = source_path.c_str();
  separator_str_ = std::string(separator_view_->Text()).c_str();
  dir_path_str_ = folder_path.c_str();
  status_bar_->SetMaxValue((float)total_size_);
  refresh_btn_->SetEnabled(source_entry.Exists());
  join_btn_->SetEnabled(
      join_in_progress_ ||
      (output_dir.Exists() && source_entry.Exists() && no_of_pieces_ > 1));
}

void FileJoinerWindow::refresh_info() {
  // NewGUI port: a new calculation replaces one still running, whose answer is
  // ignored (Haiku's version canceled it and waited on the window's thread, and
  // passed the cancel flag wrongly)
  calc_generation_++;
  auto* msg = new BMessage('calc');
  (void)msg->AddString(path_field, std::string(file_path_view_->Text()));
  (void)msg->AddString("separator", std::string(separator_view_->Text()));
  (void)msg->AddInt32("generation", calc_generation_);
  (void)msg->AddMessenger("window", BMessenger(this));
  const thread_id thread =
      spawn_thread(calcsize, "_calcsize", B_NORMAL_PRIORITY, (void*)msg);
  if (thread < 0) {
    delete msg;
    return;
  }
  resume_thread(thread);
}

void FileJoinerWindow::delete_chunks(const char* first_chunk_path_str,
                                     const char* separator) {
  for (const std::string& path : chunk_paths(first_chunk_path_str, separator)) {
    BEntry(path.c_str()).Remove();
  }
}

void FileJoinerWindow::toggle_window_height(bool expand) {
  // NewGUI port: at once (Haiku's version animated it); the height is fixed by
  // the size limits
  const float height = expand ? show_progress_ : hide_progress_;
  SetSizeLimits(min_width_, kSizeUnlimited, height, height);
  ResizeTo(Frame().Width(), height);
}

int32 FileJoinerWindow::calcsize(void* arg) {
  // Thread that computes the number and total size of the pieces of the chosen
  // first piece, or of the files of a chosen folder
  std::unique_ptr<BMessage> msg(static_cast<BMessage*>(arg));
  const BMessenger window = msg->GetMessenger("window", BMessenger());
  int32 file_count = 0;
  off_t total_size = 0;

  const BEntry entry(std::string(msg->GetString(path_field, "")).c_str(), true);
  if (entry.IsDirectory()) {
    BDirectory dir(&entry);
    BEntry child;
    while (dir.GetNextEntry(&child, false) == B_OK) {
      if (child.IsFile()) {
        off_t size = 0;
        child.GetSize(&size);
        file_count++;
        total_size += size;
      }
    }
  } else {
    BPath path;
    entry.GetPath(&path);
    if (path.Path() != nullptr) {
      find_chunks(path.Path(),
                  std::string(msg->GetString("separator", "_")).c_str(),
                  file_count, total_size, nullptr);
    }
    if (file_count == 0 && entry.Exists()) {
      file_count = 1;
      entry.GetSize(&total_size);
    }
  }

  BMessage reply(M_CALC_COMPLETE);
  (void)reply.AddInt32(count_field, file_count);
  (void)reply.AddInt64(size_field, total_size);
  (void)reply.AddInt32("generation", msg->GetInt32("generation", 0));
  (void)window.SendMessage(reply);
  return 0;
}

int32 FileJoinerWindow::joiner(void* arg) {
  // The thread that does controls the join process
  std::unique_ptr<BMessage> data(static_cast<BMessage*>(arg));
  BMessenger window = data->GetMessenger("window", BMessenger());
  volatile bool* cancel = static_cast<volatile bool*>(
      const_cast<void*>(data->GetPointer("cancel", nullptr)));
  const status_t result = join_file(
      std::string(data->GetString("chunk", "")).c_str(),
      std::string(data->GetString("folder", "")).c_str(),
      std::string(data->GetString("separator", "_")).c_str(), &window, cancel);

  BMessage complete_msg(M_OPERATION_COMPLETE);
  (void)complete_msg.AddInt32(result_field, result);
  (void)window.SendMessage(complete_msg);
  return result;
}

}  // namespace beezer_app
