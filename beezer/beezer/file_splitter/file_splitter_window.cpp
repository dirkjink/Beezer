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

#include <beezer/file_splitter/file_splitter_window.hpp>

#include <beezer/beezer_string_view.hpp>
#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/file_joiner/joiner.hpp>
#include <beezer/fs_utils/fs_utils.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/local_utils.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/select_dir_panel.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <Errors.h>
#include <File.h>
#include <OS.h>
#include <Path.h>
#include <StorageDefs.h>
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
#include <libngui/PopUpMenu.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>

namespace beezer_app {

namespace {

const uint32 msg_answer_force_close = 'afcl';

// B_FOLLOW_LEFT_RIGHT and B_FOLLOW_RIGHT (with B_FOLLOW_TOP)
constexpr BResizingMode follow_left_right = {
    .horizontal = BHorizontalFollow::LeftRight,
    .vertical = BVerticalFollow::Top};
constexpr BResizingMode follow_right = {.horizontal = BHorizontalFollow::Right,
                                        .vertical = BVerticalFollow::Top};

// The digits and the characters that cannot be in a separator
void disallow_separator_chars(BTextView* text_view) {
  for (const char character : {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
                               ':', '/', '\\', '*', '?'}) {
    text_view->DisallowChar(static_cast<uint8>(character));
  }
}

}  // namespace

FileSplitterWindow::FileSplitterWindow(RecentMgr* files, RecentMgr* dirs)
    : BWindow(gfx::Rect{.x0 = 10, .y0 = 10, .x1 = 541, .y1 = 351},
              str(s_file_splitter_title), BWindowLook::Titled,
              BWindowFeel::Normal, BWindowFlag::NotZoomable),

      sep_string_("_"),

      recent_split_files_(files),
      recent_split_dirs_(dirs) {
  const gfx::Rect bounds = Bounds();
  auto back_view =
      std::make_unique<BevelView>(bounds, "FileSplitterWindow:BackView",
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
  const SharedBitmap split_bmp =
      BitmapPool::load_app_vector("Img:FileSplitter", 32, 32);
  const float bmp_size = 32;
  add(back_view_, std::make_unique<BevelView>(
                      gfx::Rect{.x0 = -1,
                                .y0 = bmp_size + (4 * ui_margin),
                                .x1 = bounds.x1,
                                .y1 = bmp_size + (4 * ui_margin) + 2},
                      "FileSplitterWindow:SepView1", bt_inset,
                      follow_left_right, BViewFlag::WillDraw));
  auto* split_bmp_view =
      add(back_view_, std::make_unique<StaticBitmapView>(
                          gfx::Rect{.x0 = ui_margin * 5,
                                    .y0 = ui_margin * 2,
                                    .x1 = bmp_size + (ui_margin * 5),
                                    .y1 = bmp_size + (ui_margin * 2)},
                          "FileSplitterWindow:splitBmpView", split_bmp));
  const gfx::Rect bmp_frame = split_bmp_view->Frame();
  const float description_top =
      bmp_frame.y0 + (bmp_frame.Height() / 2) - norm_font_height;
  desc_str_ = add(back_view_,
                  std::make_unique<BStringView>(
                      gfx::Rect{.x0 = bmp_frame.x1 + (ui_margin * 3),
                                .y0 = description_top,
                                .x1 = bounds.x1 - 1,
                                .y1 = description_top + total_font_height},
                      "FileSplitterWindow:DescStr", str(s_file_splitter_desc)));
  desc_str_->ResizeToPreferred();
  desc_str2_ = add(back_view_, std::make_unique<BStringView>(
                                   gfx::Rect{.x0 = desc_str_->Frame().x0,
                                             .y0 = desc_str_->Frame().y1 + 1,
                                             .x1 = bounds.x1 - 1,
                                             .y1 = desc_str_->Frame().y1 + 2},
                                   "FileSplitterWindow:DescStr2",
                                   str(s_file_splitter_desc2)));
  desc_str2_->ResizeToPreferred();

  // The inner part: what to split, where to, how
  const float inner_top = bmp_size + (4 * ui_margin) + 2 + ui_margin;
  inner_view_ = add(back_view_, std::make_unique<BevelView>(
                                    gfx::Rect{.x0 = ui_margin,
                                              .y0 = inner_top,
                                              .x1 = bounds.x1 - ui_margin,
                                              .y1 = bounds.y1 - ui_margin},
                                    "FileSplitterWindow:InnerView", bt_no_bevel,
                                    follow_left_right, BViewFlag::WillDraw));
  const float inner_width = inner_view_->Frame().Width();

  auto file_menu = std::make_unique<BMenu>(str(s_file_to_split));
  file_menu_ = file_menu.get();
  file_field_ = add(
      inner_view_,
      std::make_unique<BMenuField>(
          gfx::Rect{.x0 = ui_margin,
                    .y0 = ui_margin,
                    .x1 = ui_margin +
                          back_view_->StringWidth(str(s_file_to_split)) + 40,
                    .y1 = ui_margin + 1},
          "FileSplitterWindow:FileField", "", std::move(file_menu)));
  file_field_->SetDivider(0);
  file_field_->ResizeToPreferred();

  auto folder_menu = std::make_unique<BMenu>(str(s_folder_for_pieces));
  folder_menu_ = folder_menu.get();
  const float folder_top = file_field_->Frame().y1 + ui_margin - 1;
  folder_field_ =
      add(inner_view_,
          std::make_unique<BMenuField>(
              gfx::Rect{
                  .x0 = ui_margin,
                  .y0 = folder_top,
                  .x1 = ui_margin +
                        back_view_->StringWidth(str(s_folder_for_pieces)) + 40,
                  .y1 = folder_top + 1},
              "FileSplitterWindow:FolderField", "", std::move(folder_menu)));
  folder_field_->SetDivider(0);
  folder_field_->ResizeToPreferred();

  float max_width =
      std::max(folder_field_->Frame().Width(), file_field_->Frame().Width());
  for (const char* text : {str(s_size_of_pieces), str(s_custom_size_prompt),
                           str(s_number_of_pieces), str(s_split_file_size),
                           str(s_split_separator)}) {
    max_width = std::max(max_width, back_view_->StringWidth(text));
  }
  max_width += 2 * ui_margin;

  // The paths with their "Select..." buttons
  BString button_text = str(s_prefs_paths_select);
  button_text << "...";
  float path_right = inner_width - (2 * ui_margin) - button_width;
  auto make_path_field = [&](BMenuField* field, const char* name,
                             uint32 command, BButton** button) {
    const float top = field->Frame().y0 + 2;
    auto control = std::make_unique<BTextControl>(
        gfx::Rect{.x0 = max_width, .y0 = top, .x1 = path_right, .y1 = top + 1},
        name, "", "", nullptr, follow_left_right);
    control->SetDivider(0);
    control->SetModificationMessage(std::make_unique<BMessage>(M_UPDATE_DATA));
    BTextControl* added = add(inner_view_, std::move(control));
    const gfx::Rect frame = added->Frame();
    *button = add(inner_view_,
                  std::make_unique<BButton>(
                      gfx::Rect{.x0 = frame.x1 + ui_margin,
                                .y0 = frame.y0 - 4,
                                .x1 = frame.x1 + ui_margin + button_width,
                                .y1 = frame.y0 - 4 + button_height},
                      std::string(name) + "Btn", button_text.String(),
                      std::make_unique<BMessage>(command), follow_right));
    return added;
  };
  file_path_view_ =
      make_path_field(file_field_, "FileSplitterView:FilePathView",
                      M_SELECT_SPLIT_FILE, &select_file_btn_);
  folder_path_view_ =
      make_path_field(folder_field_, "FileSplitterView:FolderPathView",
                      M_SELECT_SPLIT_FOLDER, &select_folder_btn_);

  // The size of the pieces: predefined or custom
  auto size_pop_up = std::make_unique<BPopUpMenu>("Sizes", true, true);
  size_pop_up_ = size_pop_up.get();
  size_pop_up_->AddItem(std::make_unique<BMenuItem>(
      str(s_custom_size), std::make_unique<BMessage>(M_CUSTOM_SIZE)));
  size_pop_up_->AddSeparatorItem();
  for (const char* label :
       {str(s_144_mb_floppy), str(s_120_mb_floppy), str(s_100_mb_zip),
        str(s_250_mb_zip), str(s_650_mb_cd), str(s_700_mb_cd), str(s_800_mb_cd),
        str(s_1_gb_jaz), str(s_2_gb_jaz)}) {
    size_pop_up_->AddItem(std::make_unique<BMenuItem>(
        label, std::make_unique<BMessage>(M_PREDEFINED_SIZE)));
  }
  size_pop_up_->ItemAt(0L)->SetMarked(true);
  const float size_top =
      std::max(folder_field_->Frame().y1, folder_path_view_->Frame().y1) +
      ui_margin - 1;
  size_field_ =
      add(inner_view_, std::make_unique<BMenuField>(
                           gfx::Rect{.x0 = ui_margin,
                                     .y0 = size_top,
                                     .x1 = inner_width - ui_margin,
                                     .y1 = size_top + 1},
                           "FileSplitterWindow:SizeField",
                           str(s_size_of_pieces), std::move(size_pop_up)));
  size_field_->SetDivider(max_width - ui_margin - 1);
  size_field_->ResizeToPreferred();
  size_field_->ResizeTo(inner_width - (2 * ui_margin),
                        size_field_->Frame().Height());

  const float custom_top = size_field_->Frame().y1 + ui_margin - 1;
  custom_size_view_ = add(
      inner_view_,
      std::make_unique<BTextControl>(gfx::Rect{.x0 = ui_margin,
                                               .y0 = custom_top,
                                               .x1 = max_width + 90,
                                               .y1 = custom_top + 1},
                                     "FileSplitterWindow:CustomSizeView",
                                     str(s_custom_size_prompt), "", nullptr));
  custom_size_view_->SetDivider(max_width - ui_margin - 3);
  custom_size_view_->SetModificationMessage(
      std::make_unique<BMessage>(M_UPDATE_DATA));

  // !! IMPORTANT !! Order is very critical, if the order below changes, the
  // change must also be reflected in "update_data()" function
  auto prefix_pop_up = std::make_unique<BPopUpMenu>("SizePrefix", true, true);
  prefix_pop_up_ = prefix_pop_up.get();
  for (const char* label : {str(s_prefix_bytes), str(s_prefix_kb),
                            str(s_prefix_mb), str(s_prefix_gb)}) {
    prefix_pop_up_->AddItem(std::make_unique<BMenuItem>(
        label, std::make_unique<BMessage>(M_UPDATE_DATA)));
  }
  prefix_pop_up_->ItemAt(2L)->SetMarked(true);
  const gfx::Rect custom_frame = custom_size_view_->Frame();
  prefix_field_ =
      add(inner_view_,
          std::make_unique<BMenuField>(
              gfx::Rect{.x0 = custom_frame.x1 + ui_margin,
                        .y0 = custom_frame.y0 - 2,
                        .x1 = custom_frame.x1 + ui_margin + 80,
                        .y1 = custom_frame.y0 - 1},
              "FileSplitterWindow:PrefixView", "", std::move(prefix_pop_up)));
  prefix_field_->SetDivider(0);
  prefix_field_->ResizeToPreferred();

  const float sep_top = prefix_field_->Frame().y1 + ui_margin;
  separator_view_ = add(inner_view_, std::make_unique<BTextControl>(
                                         gfx::Rect{.x0 = ui_margin,
                                                   .y0 = sep_top,
                                                   .x1 = custom_frame.x1,
                                                   .y1 = sep_top + 1},
                                         "FileSplitter:SeparatorView",
                                         str(s_split_separator), "_", nullptr));
  separator_view_->SetDivider(custom_size_view_->Divider());
  separator_view_->TextView()->SetMaxBytes(128);
  disallow_separator_chars(separator_view_->TextView());
  separator_view_->SetModificationMessage(
      std::make_unique<BMessage>(M_SEPARATOR_CHANGED));

  // The options, right of a line
  float line_left =
      std::max(prefix_field_->Frame().x1, separator_view_->Frame().x1) +
      (3 * ui_margin);
  add(inner_view_,
      std::make_unique<BevelView>(gfx::Rect{.x0 = line_left,
                                            .y0 = custom_frame.y0 - 2,
                                            .x1 = line_left + 2,
                                            .y1 = separator_view_->Frame().y1},
                                  "FileSplitterWindow:sepView4", bt_inset,
                                  kFollowLeftTop, BViewFlag::WillDraw));
  float top = custom_frame.y0 - 2;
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
  open_dir_chk_ = check_box("FileSplitterWindow:OpenDirChk",
                            str(s_open_dir_after_split), true);
  close_chk_ =
      check_box("FileSplitterWindow:CloseChk", str(s_close_after_split), true);
  create_chk_ =
      check_box("FileSplitterWindow:CreateChk", str(s_create_exe), false);

  float inner_bottom =
      std::max(separator_view_->Frame().y1, create_chk_->Frame().y1) +
      ui_margin;
  inner_view_->ResizeTo(inner_width, inner_bottom);
  inner_bottom = inner_view_->Frame().y1;

  // The number and size of the pieces
  add(back_view_,
      std::make_unique<BevelView>(gfx::Rect{.x0 = -1,
                                            .y0 = inner_bottom + ui_margin + 1,
                                            .x1 = bounds.x1,
                                            .y1 = inner_bottom + ui_margin + 3},
                                  "FileSplitterWindow:SepView2", bt_inset,
                                  follow_left_right, BViewFlag::WillDraw));
  const float info_top = inner_bottom + (3 * ui_margin) + 3;
  auto* no_pieces_str = add(back_view_, std::make_unique<BStringView>(
                                            gfx::Rect{.x0 = 2 * ui_margin,
                                                      .y0 = info_top,
                                                      .x1 = (2 * ui_margin) + 1,
                                                      .y1 = info_top + 1},
                                            "FileSplitterWindow:noPiecesStr",
                                            str(s_number_of_pieces)));
  no_pieces_str->ResizeToPreferred();
  const float value_left = inner_view_->Frame().x0 + max_width + ui_margin;
  pieces_str_ =
      add(back_view_, std::make_unique<BeezerStringView>(
                          gfx::Rect{.x0 = value_left - 3,
                                    .y0 = no_pieces_str->Frame().y0,
                                    .x1 = bounds.x1 - ui_margin,
                                    .y1 = no_pieces_str->Frame().y1 + 1},
                          "FileSplitterWindow:PiecesStr", "-"));
  pieces_str_->SetViewColor(background_color);

  const float size_info_top = no_pieces_str->Frame().y1 + ui_margin - 1;
  auto* size_str = add(
      back_view_, std::make_unique<BStringView>(
                      gfx::Rect{.x0 = no_pieces_str->Frame().x0,
                                .y0 = size_info_top,
                                .x1 = no_pieces_str->Frame().x0 + 1,
                                .y1 = size_info_top + 1},
                      "FileSplitterWindow:sizeStr", str(s_split_file_size)));
  size_str->ResizeToPreferred();
  size_str_ = add(back_view_,
                  std::make_unique<BStringView>(
                      gfx::Rect{.x0 = value_left,
                                .y0 = size_str->Frame().y0,
                                .x1 = bounds.x1 - ui_margin,
                                .y1 = size_str->Frame().y1},
                      "FileSplitterWindow:SizeStr", "-", follow_left_right));

  // The split button and the progress below
  const float line_top = size_str_->Frame().y1 + ui_margin;
  split_btn_ =
      add(back_view_,
          std::make_unique<BButton>(
              gfx::Rect{.x0 = bounds.x1 - (2 * ui_margin) - button_width - 3,
                        .y0 = line_top - ui_margin - 6 - button_height,
                        .x1 = bounds.x1 - (2 * ui_margin) - 3,
                        .y1 = line_top - ui_margin - 6},
              "FileSplitterWindow:SplitBtn", str(s_split),
              std::make_unique<BMessage>(M_SPLIT_NOW), follow_right));
  SetDefaultButton(split_btn_);
  split_btn_->SetEnabled(false);

  add(back_view_,
      std::make_unique<BevelView>(
          gfx::Rect{
              .x0 = -1, .y0 = line_top, .x1 = bounds.x1, .y1 = line_top + 2},
          "FileSplitterWindow:SepView3", bt_inset, follow_left_right,
          BViewFlag::WillDraw));
  const float status_top = line_top + (2 * ui_margin) + 3;
  status_bar_ = add(back_view_, std::make_unique<BStatusBar>(
                                    gfx::Rect{.x0 = 3 * ui_margin,
                                              .y0 = status_top,
                                              .x1 = bounds.x1 - (3 * ui_margin),
                                              .y1 = status_top + 1},
                                    "FileSplitterWindow:StatusBar"));
  status_bar_->ResizeToPreferred();
  status_bar_->SetResizingMode(follow_left_right);
  status_bar_->ResizeTo(bounds.x1 - (6 * ui_margin),
                        status_bar_->Frame().Height());
  status_bar_->SetBarHeight(progressbar_height);
  status_bar_->SetBarColor(progress_color);

  // Resize window as needed
  hide_progress_ = line_top + ui_margin;
  show_progress_ = status_bar_->Frame().y1 + ui_margin;

  // The width the texts need
  float max_label_len =
      std::max(desc_str_->Frame().x1, desc_str2_->Frame().x1) +
      (2 * ui_margin * 5);
  max_label_len = std::max({max_label_len,
                            inner_view_->Frame().x0 + open_dir_chk_->Frame().x1,
                            inner_view_->Frame().x0 + create_chk_->Frame().x1});
  max_label_len += 2 * ui_margin;
  min_width_ = std::max(max_label_len, 540.0F);
  toggle_window_height(false);
  if (Frame().Width() < min_width_) {
    ResizeTo(min_width_, Frame().Height());
  }

  // Center window on-screen
  CenterOnScreen();

  // Change focus
  file_path_view_->MakeFocus(true);
  update_recent_menus();
}

FileSplitterWindow::~FileSplitterWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it)
  (void)AppMessenger().SendMessage(msg_close_file_splitter);
}

bool FileSplitterWindow::QuitRequested() {
  // NewGUI port: the question does not wait; the window closes when the split
  // is done (or canceled)
  if (split_in_progress_) {
    if (!quit_now_) {
      auto alert = std::make_unique<BAlert>(
          "Quit", str(s_force_split_close_warning), str(s_dont_force_close),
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

  return BWindow::QuitRequested();
}

void FileSplitterWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case M_SPLIT_NOW: {
      on_split_now();
      break;
    }

    case msg_answer_force_close: {
      on_answer_force_close(message);
      break;
    }

    case BZR_UPDATE_PROGRESS: {
      const float delta = message->GetFloat("delta", 0);
      const int percent =
          (int)std::ceil(100 * ((status_bar_->CurrentValue() + delta) /
                                status_bar_->MaxValue()));
      BString percent_str;
      percent_str << percent << "%";
      BString text = str(s_splitting_file);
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

    case M_SELECT_SPLIT_FILE: {
      on_select_split_file();
      break;
    }

    case M_SPLIT_FILE_SELECTED:
    case msg_tools_file_splitter: {
      on_split_file_selected(message);
      break;
    }

    case M_SELECT_SPLIT_FOLDER: {
      on_select_split_folder();
      break;
    }

    case M_SPLIT_FOLDER_SELECTED: {
      on_split_folder_selected(message);
      break;
    }

    case M_CUSTOM_SIZE: {
      custom_size_view_->SetEnabled(true);
      prefix_field_->SetEnabled(true);
      update_data();
      break;
    }

    case M_PREDEFINED_SIZE: {
      custom_size_view_->SetText("");
      custom_size_view_->SetEnabled(false);
      prefix_field_->SetEnabled(false);
      update_data();
      break;
    }

    case M_UPDATE_DATA:
    case M_SEPARATOR_CHANGED: {
      update_data();
      break;
    }

    case msg_recent_split_file: {
      // the path the recent item has (not its label, which may show the name
      // only)
      file_path_view_->SetText(message->GetString(recent_split_file_field, ""));
      break;
    }

    case msg_recent_split_dir: {
      folder_path_view_->SetText(
          message->GetString(recent_split_dir_field, ""));
      break;
    }

    case kSimpleData: {
      on_simple_data(message);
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

void FileSplitterWindow::on_split_now() {
  if (!split_in_progress_) {
    update_data();
    if (fragment_count_ == 0) {
      return;
    }
    toggle_window_height(true);
    cancel_ = false;

    BPath file_path;
    file_entry_.GetPath(&file_path);
    BEntry dir_entry;
    dest_dir_.GetEntry(&dir_entry);
    BPath dir_path;
    dir_entry.GetPath(&dir_path);

    auto* data = new BMessage('splt');
    (void)data->AddString("file", file_path.Path());
    (void)data->AddString("folder", dir_path.Path());
    (void)data->AddInt64("size", (int64)fragment_size_);
    (void)data->AddInt32("count", fragment_count_);
    (void)data->AddString("separator", sep_string_.String());
    (void)data->AddPointer("cancel", (const void*)&cancel_);
    (void)data->AddMessenger("window", BMessenger(this));
    const thread_id thread =
        spawn_thread(splitter, "_splitter", B_NORMAL_PRIORITY, (void*)data);
    if (thread < 0) {
      delete data;
      return;
    }
    resume_thread(thread);
    split_btn_->SetLabel(str(s_cancel));
    split_in_progress_ = true;
    SetDefaultButton(nullptr);
  } else {
    cancel_ = true;
    split_btn_->SetEnabled(false);
  }
}

void FileSplitterWindow::on_answer_force_close(BMessage* message) {
  if (message->GetInt32("which", 0) == 1L && split_in_progress_) {
    cancel_ = true;
    split_btn_->SetEnabled(false);
  } else if (!split_in_progress_) {
    (void)PostMessage(kQuitRequested);
  }
}

void FileSplitterWindow::on_operation_complete(BMessage* message) {
  split_in_progress_ = false;
  split_btn_->SetEnabled(true);
  SetDefaultButton(split_btn_);
  const status_t result = message->GetInt32(result_field, BZR_ERROR);
  first_chunk_name_ =
      std::string(message->GetString("first_chunk", "")).c_str();
  toggle_window_height(false);
  status_bar_->Reset();

  std::unique_ptr<BAlert> alert;
  if (result == BZR_DONE) {
    alert =
        std::make_unique<BAlert>("Done", str(s_split_success), str(s_ok), "",
                                 "", BButtonWidth::AsUsual, BAlertType::Info);
  } else if (result == BZR_CANCEL) {
    alert = std::make_unique<BAlert>("Cancel", str(s_split_cancel), str(s_ok),
                                     "", "", BButtonWidth::AsUsual,
                                     BAlertType::Warning);
  } else {
    alert =
        std::make_unique<BAlert>("Error", str(s_split_error), str(s_ok), "", "",
                                 BButtonWidth::AsUsual, BAlertType::Stop);
  }

  if (result == BZR_DONE && create_chk_->Value() == kControlOn) {
    create_self_joiner();
  }

  // In case of no-errors with input files and output dirs, save them to
  // recent lists
  BEntry dir_entry;
  dest_dir_.GetEntry(&dir_entry);
  BPath dir_path;
  dir_entry.GetPath(&dir_path);
  if (result == BZR_DONE || result == BZR_CANCEL) {
    BPath path;
    file_entry_.GetPath(&path);
    recent_split_files_->add_path(path.Path());
    recent_split_dirs_->add_path(dir_path.Path());
    update_recent_menus();
  }

  split_btn_->SetLabel(str(s_split));
  alert->SetShortcut(0L, keys::kEscape);
  (void)BAlert::Go(std::move(alert));

  if (open_dir_chk_->Value() == kControlOn) {
    open_folder(dir_path.Path());
  }

  if (quit_now_ || (result == BZR_DONE && close_chk_->Value() == kControlOn)) {
    (void)PostMessage(kQuitRequested);
  }
}

void FileSplitterWindow::on_select_split_file() {
  if (file_panel_ == nullptr) {
    file_panel_ = std::make_unique<BFilePanel>(
        BFilePanelMode::Open, BMessenger(this), std::string_view(),
        BNodeFlavor::File, false,
        std::make_unique<BMessage>(M_SPLIT_FILE_SELECTED));
    file_panel_->SetTitle(str(s_split_file_select_title));
  }
  (void)file_panel_->Show();
}

void FileSplitterWindow::on_split_file_selected(BMessage* message) {
  const std::string path(message->GetString("paths", ""));
  if (path.empty()) {
    return;
  }

  file_path_view_->SetText(path);
  BPath parent_path;
  BPath(path.c_str()).GetParent(&parent_path);
  folder_path_view_->SetText(parent_path.Path());
  update_data();
  if (message->what == msg_tools_file_splitter &&
      custom_size_view_->IsEnabled()) {
    custom_size_view_->MakeFocus(true);
  }
}

void FileSplitterWindow::on_select_split_folder() {
  if (dir_panel_ == nullptr) {
    dir_panel_ = std::make_unique<SelectDirPanel>(
        BMessenger(this), std::string_view(),
        std::make_unique<BMessage>(M_SPLIT_FOLDER_SELECTED));
    dir_panel_->SetButtonLabel(BFilePanelButton::Default,
                               str(s_split_folder_select));
    dir_panel_->SetTitle(str(s_split_folder_select_title));
  }
  (void)dir_panel_->Show();
}

void FileSplitterWindow::on_split_folder_selected(BMessage* message) {
  const std::string path(message->GetString("paths", ""));
  if (!path.empty()) {
    folder_path_view_->SetText(path);
  }
}

void FileSplitterWindow::on_simple_data(BMessage* message) {
  // Handle drag 'n drop from the file manager (NewGUI: the paths in
  // "paths")
  const std::string path(message->GetString("paths", ""));
  const BEntry entry(path.c_str(), true);
  BPath entry_path;
  entry.GetPath(&entry_path);
  if (entry.IsFile()) {  // File is dropped
    file_path_view_->SetText(entry_path.Path());
  } else if (entry.IsDirectory()) {  // Folder is dropped
    folder_path_view_->SetText(entry_path.Path());
  }
}

void FileSplitterWindow::toggle_window_height(bool expand) {
  // NewGUI port: at once (Haiku's version animated it); the height is fixed by
  // the size limits
  const float height = expand ? show_progress_ : hide_progress_;
  SetSizeLimits(min_width_, kSizeUnlimited, height, height);
  ResizeTo(Frame().Width(), height);
}

int64 FileSplitterWindow::chosen_fragment_size() const {
  // The size of each piece that the user has selected, in bytes
  if (!custom_size_view_->IsEnabled()) {
    // Predefined size
    BString size_label = size_pop_up_->FindMarked()->Label().c_str();
    const int32 index = size_label.FindFirst("-");
    size_label.Truncate(index - 1);
    return bytes_from_string((char*)size_label.String());
  }

  static constexpr std::array<const char*, 4> units = {"bytes", "KiB", "MiB",
                                                       "GiB"};
  BString val;
  val << std::string(custom_size_view_->Text()).c_str();
  val << " ";
  const int32 unit = prefix_pop_up_->FindMarkedIndex();
  if (unit >= 0 && std::cmp_less(unit, units.size())) {
    val << units[static_cast<size_t>(unit)];
  }
  return bytes_from_string((char*)val.String());
}

void FileSplitterWindow::show_pieces(off_t size, int64 fragment_size) {
  pieces_str_->set_high_color(black_color);
  if (fragment_size > 0) {
    const int64 no_of_pieces = size / fragment_size;
    if (no_of_pieces <= 0 && !custom_size_view_->TextView()->Text().empty()) {
      pieces_str_->set_text(str(s_wrong_split_size));
      pieces_str_->set_high_color(gfx::Color::FromRgba8(210, 0, 0, 255));
    } else if (no_of_pieces > max_fragment_count) {
      pieces_str_->set_text(str(s_too_many_pieces));
      pieces_str_->set_high_color(gfx::Color::FromRgba8(0, 0, 210, 255));
    } else {
      fragment_count_ = (uint16)no_of_pieces;
      if (std::cmp_less((fragment_count_ * fragment_size_), size)) {
        fragment_count_++;
      }
      BString temp;
      temp << fragment_count_;
      pieces_str_->set_text(temp.String());
    }
  } else if (fragment_size < 0) {
    pieces_str_->set_text(str(s_wrong_split_size));
    pieces_str_->set_high_color(gfx::Color::FromRgba8(210, 0, 0, 255));
  } else {
    pieces_str_->set_text("-");
  }
}

void FileSplitterWindow::update_data() {
  // Updates the filename entry, folder entry, size and number of pieces display
  // etc
  fragment_count_ = 0;
  fragment_size_ = 0;
  file_entry_.SetTo(std::string(file_path_view_->Text()).c_str(), true);
  dest_dir_.SetTo(std::string(folder_path_view_->Text()).c_str());
  sep_string_ = std::string(separator_view_->Text()).c_str();
  if (sep_string_.Length() == 0) {
    sep_string_ = "_";
  }

  if (file_entry_.Exists() && file_entry_.IsFile()) {
    off_t size = 0;
    file_entry_.GetSize(&size);
    BString size_str = locale_string_from_bytes(size);
    if (size > 1024L) {
      size_str << "  " << "(" << comma_format_string(size) << " "
               << str(s_prefix_bytes) << ")";
    }
    size_str_->SetText(size_str.String());

    const int64 fragment_size = chosen_fragment_size();
    fragment_size_ = fragment_size > 0 ? (uint64)fragment_size : 0;

    show_pieces(size, fragment_size);

    status_bar_->SetMaxValue((float)size);
  } else {
    size_str_->SetText("-");
    pieces_str_->set_text("-");
  }

  split_btn_->SetEnabled(split_in_progress_ ||
                         (fragment_count_ > 0 && fragment_size_ > 0 &&
                          dest_dir_.InitCheck() == B_OK &&
                          !separator_view_->TextView()->Text().empty()));
}

void FileSplitterWindow::update_recent_menus() {
  recent_split_files_->update_menu(file_menu_, recent_split_file_field,
                                   BMessenger());
  recent_split_dirs_->update_menu(folder_menu_, recent_split_dir_field,
                                  BMessenger());
}

void FileSplitterWindow::create_self_joiner() {
  // NewGUI port: a shell script beside the pieces joins them (Haiku's version
  // copied its JoinerStub program there and gave it the name of the first piece
  // and the separator as resources)
  BEntry dir_entry;
  dest_dir_.GetEntry(&dir_entry);
  BPath dir_path;
  dir_entry.GetPath(&dir_path);
  BString first_chunk = dir_path.Path();
  first_chunk << "/" << first_chunk_name_;

  BString base_name;
  const std::vector<std::string> chunks =
      chunk_paths(first_chunk.String(), sep_string_.String(), &base_name);
  if (chunks.empty()) {
    return;
  }

  auto quote = [](const std::string& text) {
    std::string quoted = "'";
    for (const char c : text) {
      quoted += c == '\'' ? std::string("'\\''") : std::string(1, c);
    }
    return quoted + "'";
  };

  // The names only in quotes, never in a comment (a line break in a name would
  // end it), and after
  // "--" (a name starting with '-' is no option)
  std::string script =
      "#!/bin/sh\n# Joins the pieces made by Beezer\ncd \"$(dirname \"$0\")\" "
      "|| exit 1\ncat --";
  for (const std::string& chunk : chunks) {
    script += " " + quote(chunk.substr(chunk.rfind('/') + 1));
  }
  script += " > " + quote("./" + std::string(base_name.String())) + "\n";

  BString name = str(s_stub_name);
  name.IReplaceAll("%s", base_name.String());
  BString script_path = dir_path.Path();
  script_path << "/" << name;
  BFile script_file(script_path.String(),
                    B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
  if (script_file.InitCheck() != B_OK) {
    return;
  }
  (void)script_file.Write(script.data(), script.size());
  script_file.Unset();
  chmod(script_path.String(), 0755);
}

int32 FileSplitterWindow::splitter(void* arg) {
  // The thread that does controls the split process
  std::unique_ptr<BMessage> data(static_cast<BMessage*>(arg));
  BMessenger window = data->GetMessenger("window", BMessenger());
  BEntry file_entry(std::string(data->GetString("file", "")).c_str(), true);
  BDirectory dest_dir(std::string(data->GetString("folder", "")).c_str());
  const std::string separator(data->GetString("separator", "_"));
  volatile bool* cancel = static_cast<volatile bool*>(
      const_cast<void*>(data->GetPointer("cancel", nullptr)));

  BString first_chunk_name;
  const status_t result = split_file(
      &file_entry, &dest_dir, &window, (uint64)data->GetInt64("size", 0),
      (uint16)data->GetInt32("count", 0), const_cast<char*>(separator.c_str()),
      first_chunk_name, cancel);

  BMessage complete_msg(M_OPERATION_COMPLETE);
  (void)complete_msg.AddInt32(result_field, result);
  (void)complete_msg.AddString("first_chunk", first_chunk_name.String());
  (void)window.SendMessage(complete_msg);
  return result;
}

}  // namespace beezer_app
