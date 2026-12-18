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
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/file_panel.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/status_bar.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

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
constexpr ResizingMode follow_left_right = {
    .horizontal = HorizontalFollow::left_right,
    .vertical = VerticalFollow::top};
constexpr ResizingMode follow_right = {.horizontal = HorizontalFollow::right,
                                       .vertical = VerticalFollow::top};

}  // namespace

FileJoinerWindow::FileJoinerWindow(RecentMgr* dirs)
    : Window(gfx::Rect{10, 10, 521, 301}, str(s_file_joiner_title),
             WindowLook::titled, WindowFeel::normal, WindowFlag::not_zoomable),

      recent_split_dirs_(dirs) {
  const gfx::Rect window_bounds = bounds();
  auto back_view =
      std::make_unique<BevelView>(window_bounds, "FileJoinerWindow:BackView",
                                  bt_outset, follow_all, ViewFlag::will_draw);
  back_view_ = back_view.get();
  back_view_->set_view_color(background_color);
  add_child(std::move(back_view));

  const text::FontHeight fnt_ht = text::Font::plain().height();
  const float norm_font_height =
      fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading + 2.0F;
  const text::FontHeight bold_fnt_ht = text::Font::bold().height();
  const float total_font_height =
      bold_fnt_ht.ascent + bold_fnt_ht.descent + bold_fnt_ht.leading + 2.0F;
  auto add = [](View* parent, auto view) {
    auto* raw = view.get();
    parent->add_child(std::move(view));
    return raw;
  };

  // The picture and the description
  const SharedBitmap join_bmp =
      BitmapPool::load_app_vector("Img:FileJoiner", 32, 32);
  const float bmp_size = 32;
  add(back_view_,
      std::make_unique<BevelView>(
          gfx::Rect{-1, bmp_size + (4 * ui_margin), window_bounds.x1,
                    bmp_size + (4 * ui_margin) + 2},
          "FileJoinerWindow:SepView1", bt_inset, follow_left_right,
          ViewFlag::will_draw));
  auto* join_bmp_view =
      add(back_view_,
          std::make_unique<StaticBitmapView>(
              gfx::Rect{ui_margin * 5, ui_margin * 2,
                        bmp_size + (ui_margin * 5), bmp_size + (ui_margin * 2)},
              "FileJoinerWindow:splitBmpView", join_bmp));
  const gfx::Rect bmp_frame = join_bmp_view->frame();
  const float description_top =
      bmp_frame.y0 + (bmp_frame.height() / 2) - norm_font_height;
  desc_str_ = add(
      back_view_,
      std::make_unique<widgets::Label>(
          gfx::Rect{bmp_frame.x1 + (ui_margin * 3), description_top,
                    window_bounds.x1 - 1, description_top + total_font_height},
          "FileJoinerWindow:DescStr", str(s_file_joiner_desc)));
  desc_str_->resize_to_preferred();
  desc_str2_ =
      add(back_view_,
          std::make_unique<widgets::Label>(
              gfx::Rect{desc_str_->frame().x0, desc_str_->frame().y1 + 1,
                        window_bounds.x1 - 1, desc_str_->frame().y1 + 2},
              "FileJoinerWindow:DescStr2", str(s_file_joiner_desc2)));
  desc_str2_->resize_to_preferred();

  // The inner part: the first piece, the folder, the separator, the options
  const float inner_top = bmp_size + (4 * ui_margin) + 2 + ui_margin;
  inner_view_ = add(back_view_, std::make_unique<BevelView>(
                                    gfx::Rect{ui_margin, inner_top,
                                              window_bounds.x1 - ui_margin,
                                              window_bounds.y1 - ui_margin},
                                    "FileJoinerWindow:InnerView", bt_no_bevel,
                                    follow_left_right, ViewFlag::will_draw));
  const float inner_width = inner_view_->frame().width();
  const float path_right = inner_width - (2 * ui_margin) - button_width;
  BString button_text = str(s_prefs_paths_select);
  button_text << "...";

  auto folder_menu =
      std::make_unique<widgets::Menu>(str(s_folder_for_joined_file));
  folder_menu_ = folder_menu.get();
  float divider =
      ui_margin + inner_view_->string_width(str(s_folder_for_joined_file)) + 36;
  for (const char* text : {str(s_first_file_to_join), str(s_split_separator),
                           str(s_number_of_pieces)}) {
    divider =
        std::max(divider, ui_margin + inner_view_->string_width(text) + 8);
  }

  file_path_view_ =
      add(inner_view_,
          std::make_unique<widgets::TextField>(
              gfx::Rect{ui_margin, ui_margin, path_right, ui_margin + 1},
              "FileJoinerWindow:FilePathView", str(s_first_file_to_join), "",
              nullptr, follow_left_right));
  file_path_view_->set_divider(divider);
  file_path_view_->set_modification_message(
      std::make_unique<Message>(msg_update_data));
  const gfx::Rect file_frame = file_path_view_->frame();
  select_file_btn_ = add(
      inner_view_,
      std::make_unique<widgets::Button>(
          gfx::Rect{inner_width - ui_margin - button_width, file_frame.y0 - 4,
                    inner_width - ui_margin, file_frame.y0 - 4 + button_height},
          "FileJoinerWindow:SelectFileBtn", button_text.String(),
          std::make_unique<Message>(msg_select_join_file), follow_right));

  const float folder_top = file_frame.y1 + ui_margin;
  folder_field_ =
      add(inner_view_,
          std::make_unique<widgets::MenuField>(
              gfx::Rect{ui_margin, folder_top, divider, folder_top + 1},
              "FileJoinerWindow:FolderField", "", std::move(folder_menu)));
  folder_field_->set_divider(0);
  folder_field_->resize_to_preferred();
  folder_path_view_ =
      add(inner_view_, std::make_unique<widgets::TextField>(
                           gfx::Rect{ui_margin + divider + 1, folder_top + 2,
                                     path_right, folder_top + 3},
                           "FileJoinerWindow:FolderPathView", "", "", nullptr,
                           follow_left_right));
  folder_path_view_->set_divider(0);
  folder_path_view_->set_modification_message(
      std::make_unique<Message>(msg_update_data));
  const gfx::Rect folder_frame = folder_path_view_->frame();
  select_folder_btn_ =
      add(inner_view_,
          std::make_unique<widgets::Button>(
              gfx::Rect{inner_width - ui_margin - button_width,
                        folder_frame.y0 - 4, inner_width - ui_margin,
                        folder_frame.y0 - 4 + button_height},
              "FileJoinerWindow:SelectFolderBtn", button_text.String(),
              std::make_unique<Message>(msg_select_join_folder), follow_right));

  const float sep_top =
      std::max(folder_frame.y1, folder_field_->frame().y1) + ui_margin + 2;
  separator_view_ = add(
      inner_view_,
      std::make_unique<widgets::TextField>(
          gfx::Rect{ui_margin, sep_top, ui_margin + divider + 50, sep_top + 1},
          "FileJoinerWindow:SeparatorView", str(s_split_separator), "_",
          nullptr));
  separator_view_->set_divider(divider + 1);
  separator_view_->text_view()->set_max_bytes(128);
  for (const char character : {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
                               ':', '/', '\\', '*', '?'}) {
    separator_view_->text_view()->disallow_char(static_cast<uint8>(character));
  }
  separator_view_->set_modification_message(
      std::make_unique<Message>(msg_separator_changed));

  // The options, right of a line
  const gfx::Rect sep_frame = separator_view_->frame();
  float line_left = sep_frame.x1 + (4 * ui_margin) + 2;
  auto* sep_view2 = add(
      inner_view_,
      std::make_unique<BevelView>(gfx::Rect{line_left, sep_frame.y0 - 2,
                                            line_left + 2, sep_frame.y0 - 1},
                                  "FileJoinerWindow:sepView2", bt_inset,
                                  follow_left_top, ViewFlag::will_draw));
  float top = sep_frame.y0;
  auto check_box = [&](const char* name, const char* label, bool on) {
    auto box = std::make_unique<widgets::CheckBox>(
        gfx::Rect{line_left + (3 * ui_margin), top,
                  line_left + (3 * ui_margin) + 1, top + 1},
        name, label, nullptr);
    box->resize_to_preferred();
    box->set_value(on ? widgets::control_on : widgets::control_off);
    top = box->frame().y1 + 1;
    return add(inner_view_, std::move(box));
  };
  open_chk_ =
      check_box("FileJoinerwindow:OpenChk", str(s_open_dir_after_join), true);
  close_chk_ =
      check_box("FileJoinerWindow:CloseChk", str(s_close_after_join), true);
  delete_chk_ =
      check_box("FileJoinerWindow:DeleteChk", str(s_delete_after_join), false);
  sep_view2->resize_to(2, delete_chk_->frame().y1 + 2 - sep_view2->frame().y0);
  inner_view_->resize_to(inner_width, delete_chk_->frame().y1 + ui_margin);
  const float inner_bottom = inner_view_->frame().y1;

  // The number of pieces and the size of the joined file
  add(back_view_, std::make_unique<BevelView>(
                      gfx::Rect{-1, inner_bottom + ui_margin + 1,
                                window_bounds.x1, inner_bottom + ui_margin + 3},
                      "FileJoinerWindow:SepView3", bt_inset, follow_left_right,
                      ViewFlag::will_draw));
  const float info_top = inner_bottom + (3 * ui_margin) + 3;
  auto* no_pieces_str = add(
      back_view_,
      std::make_unique<widgets::Label>(
          gfx::Rect{2 * ui_margin, info_top, (2 * ui_margin) + 1, info_top + 1},
          "FileJoinerWindow:noPiecesStr", str(s_number_of_pieces)));
  no_pieces_str->resize_to_preferred();
  const float value_left = inner_view_->frame().x0 + divider + 1 + ui_margin;
  pieces_str_ =
      add(back_view_,
          std::make_unique<BeezerStringView>(
              gfx::Rect{value_left - 3, no_pieces_str->frame().y0,
                        value_left + 120, no_pieces_str->frame().y1 + 1},
              "FileJoinerWindow:PiecesStr", "-"));
  pieces_str_->set_view_color(background_color);
  const float size_top = no_pieces_str->frame().y1 + ui_margin - 1;
  auto* size_str = add(
      back_view_, std::make_unique<widgets::Label>(
                      gfx::Rect{no_pieces_str->frame().x0, size_top,
                                no_pieces_str->frame().x0 + 1, size_top + 1},
                      "FileJoinerWindow:SizeLabel", str(s_joint_file_size)));
  size_str->resize_to_preferred();
  size_str_ =
      add(back_view_, std::make_unique<widgets::Label>(
                          gfx::Rect{value_left, size_str->frame().y0,
                                    value_left + 160, size_str->frame().y1},
                          "FileJoinerWindow:SizeStr", "-"));

  const float button_top = no_pieces_str->frame().y0 + ui_margin;
  refresh_btn_ =
      add(back_view_, std::make_unique<widgets::Button>(
                          gfx::Rect{value_left + 170, button_top,
                                    value_left + 170 + button_width + ui_margin,
                                    button_top + button_height},
                          "FileJoinerWindow:RefreshBtn", str(s_refresh_info),
                          std::make_unique<Message>(msg_refresh_info)));
  refresh_btn_->set_enabled(false);
  join_btn_ =
      add(back_view_,
          std::make_unique<widgets::Button>(
              gfx::Rect{window_bounds.x1 - (2 * ui_margin) - button_width - 3,
                        button_top, window_bounds.x1 - (2 * ui_margin) - 3,
                        button_top + button_height},
              "FileJoinerWindow:JoinBtn", str(s_join),
              std::make_unique<Message>(msg_join_now), follow_right));
  set_default_button(join_btn_);
  join_btn_->set_enabled(false);

  const float line_top =
      std::max(size_str_->frame().y1, join_btn_->frame().y1) + ui_margin;
  add(back_view_, std::make_unique<BevelView>(
                      gfx::Rect{-1, line_top, window_bounds.x1, line_top + 2},
                      "FileJoinerWindow:SepView4", bt_inset, follow_left_right,
                      ViewFlag::will_draw));
  const float status_top = line_top + (2 * ui_margin) + 3;
  status_bar_ =
      add(back_view_,
          std::make_unique<widgets::StatusBar>(
              gfx::Rect{3 * ui_margin, status_top,
                        window_bounds.x1 - (3 * ui_margin), status_top + 1},
              "FileJoinerWindow:StatusBar"));
  status_bar_->resize_to_preferred();
  status_bar_->set_resizing_mode(follow_left_right);
  status_bar_->resize_to(window_bounds.x1 - (6 * ui_margin),
                         status_bar_->frame().height());
  status_bar_->set_bar_height(progressbar_height);
  status_bar_->set_bar_color(progress_color);

  hide_progress_ = line_top + ui_margin;
  show_progress_ = status_bar_->frame().y1 + ui_margin;

  // Calculate minimum width of window dynamically
  float max_width = std::max({inner_view_->frame().x0 + open_chk_->frame().x1,
                              inner_view_->frame().x0 + delete_chk_->frame().x1,
                              desc_str2_->frame().x1, desc_str_->frame().x1});
  max_width += 2 * ui_margin;
  min_width_ = std::max(max_width, 520.0F);
  toggle_window_height(false);
  if (frame().width() < min_width_) {
    resize_to(min_width_, frame().height());
  }

  // Center window on-screen
  center_on_screen();

  // Set focus control
  file_path_view_->make_focus(true);
  update_recent_menus();
}

FileJoinerWindow::~FileJoinerWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it)
  (void)app_messenger().send_message(msg_close_file_joiner);
}

bool FileJoinerWindow::quit_requested() {
  // NewGUI port: the question does not wait; the window closes when the join is
  // done (or canceled)
  if (join_in_progress_) {
    if (!quit_now_) {
      auto alert = std::make_unique<widgets::Alert>(
          "Quit", str(s_force_join_close_warning), str(s_dont_force_close),
          str(s_force_close), "", ButtonWidth::as_usual,
          widgets::AlertType::warning);
      alert->set_shortcut(0L, keys::escape);
      (void)widgets::Alert::go(
          std::move(alert),
          std::make_unique<Invoker>(
              std::make_unique<Message>(msg_answer_force_close),
              Messenger(this)));
      quit_now_ = true;
    }
    return false;
  }

  // a calculation still running only answers a window that is gone
  cancel_ = true;
  return Window::quit_requested();
}

void FileJoinerWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_join_now: {
      on_join_now();
      break;
    }

    case msg_answer_force_close: {
      on_answer_force_close(message);
      break;
    }

    case msg_select_join_file: {
      on_select_join_file();
      break;
    }

    case msg_join_file_selected:
    case msg_simple_data: {
      on_join_file_selected(message);
      break;
    }

    case msg_select_join_folder: {
      on_select_join_folder();
      break;
    }

    case msg_join_folder_selected: {
      on_join_folder_selected(message);
      break;
    }

    case msg_recent_split_dir: {
      folder_path_view_->set_text(
          message->get_string(recent_split_dir_field, ""));
      update_data();
      break;
    }

    case msg_update_data: {
      update_data();
      break;
    }

    case msg_refresh_info: {
      refresh_info();
      break;
    }

    case msg_calc_complete: {
      on_calc_complete(message);
      break;
    }

    case msg_separator_changed: {
      on_separator_changed();
      break;
    }

    case bzr_update_progress: {
      const float delta = message->get_float("delta", 0);
      const int percent =
          (int)std::ceil(100 * ((status_bar_->current_value() + delta) /
                                status_bar_->max_value()));
      BString percent_str;
      percent_str << percent << "%";
      BString text = str(s_joining_file);
      text << " " << std::string(message->get_string("text", "")).c_str();
      status_bar_->update(delta, std::string_view(text.String()),
                          std::string_view(percent_str.String()));
      (void)message->send_reply(Message('DUMB'));
      break;
    }

    case msg_operation_complete: {
      on_operation_complete(message);
      break;
    }

    case msg_switch_window: {
      // NewGUI port: the application asks it to come to the front
      activate(true);
      break;
    }

    default:
      Window::message_received(message);
      break;
  }
}

void FileJoinerWindow::on_join_now() {
  if (!join_in_progress_) {
    update_data();
    toggle_window_height(true);
    cancel_ = false;
    auto* data = new Message('join');
    (void)data->add_string("chunk", chunk_path_str_.String());
    (void)data->add_string("folder", dir_path_str_.String());
    (void)data->add_string("separator", separator_str_.String());
    (void)data->add_pointer("cancel", (const void*)&cancel_);
    (void)data->add_messenger("window", Messenger(this));
    const thread_id thread =
        spawn_thread(joiner, "_joiner", B_NORMAL_PRIORITY, (void*)data);
    if (thread < 0) {
      delete data;
      return;
    }
    resume_thread(thread);
    join_btn_->set_label(str(s_cancel));
    join_in_progress_ = true;
    set_default_button(nullptr);
  } else {
    cancel_ = true;
    join_btn_->set_enabled(false);
  }
}

void FileJoinerWindow::on_answer_force_close(Message* message) {
  if (message->get_int32("which", 0) == 1L && join_in_progress_) {
    cancel_ = true;
    join_btn_->set_enabled(false);
  } else if (!join_in_progress_) {
    (void)post_message(msg_quit_requested);
  }
}

void FileJoinerWindow::on_select_join_file() {
  if (file_panel_ == nullptr) {
    file_panel_ = std::make_unique<widgets::FilePanel>(
        widgets::FilePanelMode::open, Messenger(this), std::string_view(),
        widgets::NodeFlavor::file, false,
        std::make_unique<Message>(msg_join_file_selected));
    file_panel_->set_title(str(s_join_file_select_title));
  }
  (void)file_panel_->show();
}

void FileJoinerWindow::on_join_file_selected(Message* message) {
  // Also handle drag 'n drop (NewGUI: the paths in "paths")
  const BEntry entry(std::string(message->get_string("paths", "")).c_str(),
                     true);
  BPath file_path;
  if (entry.GetPath(&file_path) != B_OK) {
    return;
  }
  file_path_view_->set_text(file_path.Path());
  file_path.GetParent(&file_path);
  folder_path_view_->set_text(file_path.Path());
  update_data();
  refresh_info();
}

void FileJoinerWindow::on_select_join_folder() {
  if (dir_panel_ == nullptr) {
    dir_panel_ = std::make_unique<SelectDirPanel>(
        Messenger(this), std::string_view(),
        std::make_unique<Message>(msg_join_folder_selected));
    dir_panel_->set_button_label(widgets::FilePanelButton::default_button,
                                 str(s_split_folder_select));
    dir_panel_->set_title(str(s_join_folder_select_title));
  }
  (void)dir_panel_->show();
}

void FileJoinerWindow::on_join_folder_selected(Message* message) {
  const std::string path(message->get_string("paths", ""));
  if (path.empty()) {
    return;
  }
  folder_path_view_->set_text(path);
  update_data();
  // No need to call refresh info when output file folder is selected
}

void FileJoinerWindow::on_calc_complete(Message* message) {
  // only the last calculation counts
  if (message->get_int32("generation", -1) != calc_generation_) {
    return;
  }

  no_of_pieces_ = message->get_int32(count_field, 0);
  total_size_ = message->get_int64(size_field, 0);
  size_str_->set_text(locale_string_from_bytes(total_size_).String());
  BString count_str;
  count_str << no_of_pieces_;
  pieces_str_->set_text(count_str.String());
  update_data();
}

void FileJoinerWindow::on_separator_changed() {
  separator_str_ = std::string(separator_view_->text()).c_str();
  if (separator_str_.Length() > 0) {
    refresh_info();
  }
}

void FileJoinerWindow::on_operation_complete(Message* message) {
  join_in_progress_ = false;
  join_btn_->set_enabled(true);
  set_default_button(join_btn_);
  const status_t result = message->get_int32(result_field, bzr_error);
  toggle_window_height(false);
  status_bar_->reset();

  std::unique_ptr<widgets::Alert> alert;
  if (result == bzr_done) {
    alert = std::make_unique<widgets::Alert>(
        "Done", str(s_join_success), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::info);
  } else if (result == bzr_cancel) {
    alert = std::make_unique<widgets::Alert>(
        "Cancel", str(s_join_cancel), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::warning);
  } else {
    alert = std::make_unique<widgets::Alert>(
        "Error", str(s_join_error), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::stop);
  }

  // In case of no-errors with input files and output dirs, save them to
  // recent lists
  if (result == bzr_done || result == bzr_cancel) {
    recent_split_dirs_->add_path(dir_path_str_.String());
    update_recent_menus();
  }

  // Find and delete source files if needed and only if the join operation
  // was successful!
  if (result == bzr_done && delete_chk_->value() == widgets::control_on) {
    delete_chunks(chunk_path_str_.String(), separator_str_.String());
  }

  // Disable buttons as needed, etc. after pieces are deleted etc it will be
  // disabled or else enabled
  refresh_info();
  update_data();
  join_btn_->set_label(str(s_join));
  alert->set_shortcut(0L, keys::escape);
  (void)widgets::Alert::go(std::move(alert));

  if (open_chk_->value() == widgets::control_on) {
    open_folder(dir_path_str_.String());
  }

  if (quit_now_ ||
      (result == bzr_done && close_chk_->value() == widgets::control_on)) {
    (void)post_message(msg_quit_requested);
  }
}

void FileJoinerWindow::update_recent_menus() {
  recent_split_dirs_->update_menu(folder_menu_, recent_split_dir_field,
                                  Messenger());
}

void FileJoinerWindow::update_data() {
  const std::string source_path(file_path_view_->text());
  const std::string folder_path(folder_path_view_->text());
  const BEntry source_entry(source_path.c_str(), true);
  separator_view_->set_enabled(source_entry.IsFile());
  const BEntry output_dir(folder_path.c_str(), false);
  chunk_path_str_ = source_path.c_str();
  separator_str_ = std::string(separator_view_->text()).c_str();
  dir_path_str_ = folder_path.c_str();
  status_bar_->set_max_value((float)total_size_);
  refresh_btn_->set_enabled(source_entry.Exists());
  join_btn_->set_enabled(
      join_in_progress_ ||
      (output_dir.Exists() && source_entry.Exists() && no_of_pieces_ > 1));
}

void FileJoinerWindow::refresh_info() {
  // NewGUI port: a new calculation replaces one still running, whose answer is
  // ignored (Haiku's version canceled it and waited on the window's thread, and
  // passed the cancel flag wrongly)
  calc_generation_++;
  auto* msg = new Message('calc');
  (void)msg->add_string(path_field, std::string(file_path_view_->text()));
  (void)msg->add_string("separator", std::string(separator_view_->text()));
  (void)msg->add_int32("generation", calc_generation_);
  (void)msg->add_messenger("window", Messenger(this));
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
  set_size_limits(min_width_, layout::size_unlimited, height, height);
  resize_to(frame().width(), height);
}

int32 FileJoinerWindow::calcsize(void* arg) {
  // Thread that computes the number and total size of the pieces of the chosen
  // first piece, or of the files of a chosen folder
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  const Messenger window = msg->get_messenger("window", Messenger());
  int32 file_count = 0;
  off_t total_size = 0;

  const BEntry entry(std::string(msg->get_string(path_field, "")).c_str(),
                     true);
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
                  std::string(msg->get_string("separator", "_")).c_str(),
                  file_count, total_size, nullptr);
    }
    if (file_count == 0 && entry.Exists()) {
      file_count = 1;
      entry.GetSize(&total_size);
    }
  }

  Message reply(msg_calc_complete);
  (void)reply.add_int32(count_field, file_count);
  (void)reply.add_int64(size_field, total_size);
  (void)reply.add_int32("generation", msg->get_int32("generation", 0));
  (void)window.send_message(reply);
  return 0;
}

int32 FileJoinerWindow::joiner(void* arg) {
  // The thread that does controls the join process
  std::unique_ptr<Message> data(static_cast<Message*>(arg));
  Messenger window = data->get_messenger("window", Messenger());
  volatile bool* cancel = message_pointer<volatile bool>(*data, "cancel");
  const status_t result = join_file(
      std::string(data->get_string("chunk", "")).c_str(),
      std::string(data->get_string("folder", "")).c_str(),
      std::string(data->get_string("separator", "_")).c_str(), &window, cancel);

  Message complete_msg(msg_operation_complete);
  (void)complete_msg.add_int32(result_field, result);
  (void)window.send_message(complete_msg);
  return result;
}

}  // namespace beezer_app
