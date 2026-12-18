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
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/status_bar.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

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
constexpr ResizingMode follow_left_right = {
    .horizontal = HorizontalFollow::left_right,
    .vertical = VerticalFollow::top};
constexpr ResizingMode follow_right = {.horizontal = HorizontalFollow::right,
                                       .vertical = VerticalFollow::top};

// The digits and the characters that cannot be in a separator
void disallow_separator_chars(widgets::TextView* text_view) {
  for (const char character : {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
                               ':', '/', '\\', '*', '?'}) {
    text_view->disallow_char(static_cast<uint8>(character));
  }
}

}  // namespace

FileSplitterWindow::FileSplitterWindow(RecentMgr* files, RecentMgr* dirs)
    : Window(gfx::Rect{10, 10, 541, 351}, str(s_file_splitter_title),
             WindowLook::titled, WindowFeel::normal, WindowFlag::not_zoomable),

      sep_string_("_"),

      recent_split_files_(files),
      recent_split_dirs_(dirs) {
  const gfx::Rect window_bounds = bounds();
  auto back_view =
      std::make_unique<BevelView>(window_bounds, "FileSplitterWindow:BackView",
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
  const SharedBitmap split_bmp =
      BitmapPool::load_app_vector("Img:FileSplitter", 32, 32);
  const float bmp_size = 32;
  add(back_view_,
      std::make_unique<BevelView>(
          gfx::Rect{-1, bmp_size + (4 * ui_margin), window_bounds.x1,
                    bmp_size + (4 * ui_margin) + 2},
          "FileSplitterWindow:SepView1", bt_inset, follow_left_right,
          ViewFlag::will_draw));
  auto* split_bmp_view =
      add(back_view_,
          std::make_unique<StaticBitmapView>(
              gfx::Rect{ui_margin * 5, ui_margin * 2,
                        bmp_size + (ui_margin * 5), bmp_size + (ui_margin * 2)},
              "FileSplitterWindow:splitBmpView", split_bmp));
  const gfx::Rect bmp_frame = split_bmp_view->frame();
  const float description_top =
      bmp_frame.y0 + (bmp_frame.height() / 2) - norm_font_height;
  desc_str_ = add(
      back_view_,
      std::make_unique<widgets::Label>(
          gfx::Rect{bmp_frame.x1 + (ui_margin * 3), description_top,
                    window_bounds.x1 - 1, description_top + total_font_height},
          "FileSplitterWindow:DescStr", str(s_file_splitter_desc)));
  desc_str_->resize_to_preferred();
  desc_str2_ =
      add(back_view_,
          std::make_unique<widgets::Label>(
              gfx::Rect{desc_str_->frame().x0, desc_str_->frame().y1 + 1,
                        window_bounds.x1 - 1, desc_str_->frame().y1 + 2},
              "FileSplitterWindow:DescStr2", str(s_file_splitter_desc2)));
  desc_str2_->resize_to_preferred();

  // The inner part: what to split, where to, how
  const float inner_top = bmp_size + (4 * ui_margin) + 2 + ui_margin;
  inner_view_ = add(back_view_, std::make_unique<BevelView>(
                                    gfx::Rect{ui_margin, inner_top,
                                              window_bounds.x1 - ui_margin,
                                              window_bounds.y1 - ui_margin},
                                    "FileSplitterWindow:InnerView", bt_no_bevel,
                                    follow_left_right, ViewFlag::will_draw));
  const float inner_width = inner_view_->frame().width();

  auto file_menu = std::make_unique<widgets::Menu>(str(s_file_to_split));
  file_menu_ = file_menu.get();
  file_field_ =
      add(inner_view_,
          std::make_unique<widgets::MenuField>(
              gfx::Rect{ui_margin, ui_margin,
                        ui_margin +
                            back_view_->string_width(str(s_file_to_split)) + 40,
                        ui_margin + 1},
              "FileSplitterWindow:FileField", "", std::move(file_menu)));
  file_field_->set_divider(0);
  file_field_->resize_to_preferred();

  auto folder_menu = std::make_unique<widgets::Menu>(str(s_folder_for_pieces));
  folder_menu_ = folder_menu.get();
  const float folder_top = file_field_->frame().y1 + ui_margin - 1;
  folder_field_ = add(
      inner_view_,
      std::make_unique<widgets::MenuField>(
          gfx::Rect{ui_margin, folder_top,
                    ui_margin +
                        back_view_->string_width(str(s_folder_for_pieces)) + 40,
                    folder_top + 1},
          "FileSplitterWindow:FolderField", "", std::move(folder_menu)));
  folder_field_->set_divider(0);
  folder_field_->resize_to_preferred();

  float max_width =
      std::max(folder_field_->frame().width(), file_field_->frame().width());
  for (const char* text : {str(s_size_of_pieces), str(s_custom_size_prompt),
                           str(s_number_of_pieces), str(s_split_file_size),
                           str(s_split_separator)}) {
    max_width = std::max(max_width, back_view_->string_width(text));
  }
  max_width += 2 * ui_margin;

  // The paths with their "Select..." buttons
  BString button_text = str(s_prefs_paths_select);
  button_text << "...";
  float path_right = inner_width - (2 * ui_margin) - button_width;
  auto make_path_field = [&](widgets::MenuField* field, const char* name,
                             uint32 command, widgets::Button** button) {
    const float top = field->frame().y0 + 2;
    auto control = std::make_unique<widgets::TextField>(
        gfx::Rect{max_width, top, path_right, top + 1}, name, "", "", nullptr,
        follow_left_right);
    control->set_divider(0);
    control->set_modification_message(
        std::make_unique<Message>(msg_update_data));
    widgets::TextField* added = add(inner_view_, std::move(control));
    const gfx::Rect frame = added->frame();
    *button =
        add(inner_view_, std::make_unique<widgets::Button>(
                             gfx::Rect{frame.x1 + ui_margin, frame.y0 - 4,
                                       frame.x1 + ui_margin + button_width,
                                       frame.y0 - 4 + button_height},
                             std::string(name) + "Btn", button_text.String(),
                             std::make_unique<Message>(command), follow_right));
    return added;
  };
  file_path_view_ =
      make_path_field(file_field_, "FileSplitterView:FilePathView",
                      msg_select_split_file, &select_file_btn_);
  folder_path_view_ =
      make_path_field(folder_field_, "FileSplitterView:FolderPathView",
                      msg_select_split_folder, &select_folder_btn_);

  // The size of the pieces: predefined or custom
  auto size_pop_up = std::make_unique<widgets::PopUpMenu>("Sizes", true, true);
  size_pop_up_ = size_pop_up.get();
  size_pop_up_->add_item(std::make_unique<widgets::MenuItem>(
      str(s_custom_size), std::make_unique<Message>(msg_custom_size)));
  size_pop_up_->add_separator_item();
  for (const char* label :
       {str(s_144_mb_floppy), str(s_120_mb_floppy), str(s_100_mb_zip),
        str(s_250_mb_zip), str(s_650_mb_cd), str(s_700_mb_cd), str(s_800_mb_cd),
        str(s_1_gb_jaz), str(s_2_gb_jaz)}) {
    size_pop_up_->add_item(std::make_unique<widgets::MenuItem>(
        label, std::make_unique<Message>(msg_predefined_size)));
  }
  size_pop_up_->item_at(0L)->set_marked(true);
  const float size_top =
      std::max(folder_field_->frame().y1, folder_path_view_->frame().y1) +
      ui_margin - 1;
  size_field_ = add(
      inner_view_,
      std::make_unique<widgets::MenuField>(
          gfx::Rect{ui_margin, size_top, inner_width - ui_margin, size_top + 1},
          "FileSplitterWindow:SizeField", str(s_size_of_pieces),
          std::move(size_pop_up)));
  size_field_->set_divider(max_width - ui_margin - 1);
  size_field_->resize_to_preferred();
  size_field_->resize_to(inner_width - (2 * ui_margin),
                         size_field_->frame().height());

  const float custom_top = size_field_->frame().y1 + ui_margin - 1;
  custom_size_view_ =
      add(inner_view_,
          std::make_unique<widgets::TextField>(
              gfx::Rect{ui_margin, custom_top, max_width + 90, custom_top + 1},
              "FileSplitterWindow:CustomSizeView", str(s_custom_size_prompt),
              "", nullptr));
  custom_size_view_->set_divider(max_width - ui_margin - 3);
  custom_size_view_->set_modification_message(
      std::make_unique<Message>(msg_update_data));

  // !! IMPORTANT !! Order is very critical, if the order below changes, the
  // change must also be reflected in "update_data()" function
  auto prefix_pop_up =
      std::make_unique<widgets::PopUpMenu>("SizePrefix", true, true);
  prefix_pop_up_ = prefix_pop_up.get();
  for (const char* label : {str(s_prefix_bytes), str(s_prefix_kb),
                            str(s_prefix_mb), str(s_prefix_gb)}) {
    prefix_pop_up_->add_item(std::make_unique<widgets::MenuItem>(
        label, std::make_unique<Message>(msg_update_data)));
  }
  prefix_pop_up_->item_at(2L)->set_marked(true);
  const gfx::Rect custom_frame = custom_size_view_->frame();
  prefix_field_ =
      add(inner_view_,
          std::make_unique<widgets::MenuField>(
              gfx::Rect{custom_frame.x1 + ui_margin, custom_frame.y0 - 2,
                        custom_frame.x1 + ui_margin + 80, custom_frame.y0 - 1},
              "FileSplitterWindow:PrefixView", "", std::move(prefix_pop_up)));
  prefix_field_->set_divider(0);
  prefix_field_->resize_to_preferred();

  const float sep_top = prefix_field_->frame().y1 + ui_margin;
  separator_view_ = add(
      inner_view_,
      std::make_unique<widgets::TextField>(
          gfx::Rect{ui_margin, sep_top, custom_frame.x1, sep_top + 1},
          "FileSplitter:SeparatorView", str(s_split_separator), "_", nullptr));
  separator_view_->set_divider(custom_size_view_->divider());
  separator_view_->text_view()->set_max_bytes(128);
  disallow_separator_chars(separator_view_->text_view());
  separator_view_->set_modification_message(
      std::make_unique<Message>(msg_separator_changed));

  // The options, right of a line
  float line_left =
      std::max(prefix_field_->frame().x1, separator_view_->frame().x1) +
      (3 * ui_margin);
  add(inner_view_, std::make_unique<BevelView>(
                       gfx::Rect{line_left, custom_frame.y0 - 2, line_left + 2,
                                 separator_view_->frame().y1},
                       "FileSplitterWindow:sepView4", bt_inset, follow_left_top,
                       ViewFlag::will_draw));
  float top = custom_frame.y0 - 2;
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
  open_dir_chk_ = check_box("FileSplitterWindow:OpenDirChk",
                            str(s_open_dir_after_split), true);
  close_chk_ =
      check_box("FileSplitterWindow:CloseChk", str(s_close_after_split), true);
  create_chk_ =
      check_box("FileSplitterWindow:CreateChk", str(s_create_exe), false);

  float inner_bottom =
      std::max(separator_view_->frame().y1, create_chk_->frame().y1) +
      ui_margin;
  inner_view_->resize_to(inner_width, inner_bottom);
  inner_bottom = inner_view_->frame().y1;

  // The number and size of the pieces
  add(back_view_, std::make_unique<BevelView>(
                      gfx::Rect{-1, inner_bottom + ui_margin + 1,
                                window_bounds.x1, inner_bottom + ui_margin + 3},
                      "FileSplitterWindow:SepView2", bt_inset,
                      follow_left_right, ViewFlag::will_draw));
  const float info_top = inner_bottom + (3 * ui_margin) + 3;
  auto* no_pieces_str = add(
      back_view_,
      std::make_unique<widgets::Label>(
          gfx::Rect{2 * ui_margin, info_top, (2 * ui_margin) + 1, info_top + 1},
          "FileSplitterWindow:noPiecesStr", str(s_number_of_pieces)));
  no_pieces_str->resize_to_preferred();
  const float value_left = inner_view_->frame().x0 + max_width + ui_margin;
  pieces_str_ =
      add(back_view_, std::make_unique<BeezerStringView>(
                          gfx::Rect{value_left - 3, no_pieces_str->frame().y0,
                                    window_bounds.x1 - ui_margin,
                                    no_pieces_str->frame().y1 + 1},
                          "FileSplitterWindow:PiecesStr", "-"));
  pieces_str_->set_view_color(background_color);

  const float size_info_top = no_pieces_str->frame().y1 + ui_margin - 1;
  auto* size_str =
      add(back_view_,
          std::make_unique<widgets::Label>(
              gfx::Rect{no_pieces_str->frame().x0, size_info_top,
                        no_pieces_str->frame().x0 + 1, size_info_top + 1},
              "FileSplitterWindow:sizeStr", str(s_split_file_size)));
  size_str->resize_to_preferred();
  size_str_ =
      add(back_view_,
          std::make_unique<widgets::Label>(
              gfx::Rect{value_left, size_str->frame().y0,
                        window_bounds.x1 - ui_margin, size_str->frame().y1},
              "FileSplitterWindow:SizeStr", "-", follow_left_right));

  // The split button and the progress below
  const float line_top = size_str_->frame().y1 + ui_margin;
  split_btn_ =
      add(back_view_,
          std::make_unique<widgets::Button>(
              gfx::Rect{window_bounds.x1 - (2 * ui_margin) - button_width - 3,
                        line_top - ui_margin - 6 - button_height,
                        window_bounds.x1 - (2 * ui_margin) - 3,
                        line_top - ui_margin - 6},
              "FileSplitterWindow:SplitBtn", str(s_split),
              std::make_unique<Message>(msg_split_now), follow_right));
  set_default_button(split_btn_);
  split_btn_->set_enabled(false);

  add(back_view_, std::make_unique<BevelView>(
                      gfx::Rect{-1, line_top, window_bounds.x1, line_top + 2},
                      "FileSplitterWindow:SepView3", bt_inset,
                      follow_left_right, ViewFlag::will_draw));
  const float status_top = line_top + (2 * ui_margin) + 3;
  status_bar_ =
      add(back_view_,
          std::make_unique<widgets::StatusBar>(
              gfx::Rect{3 * ui_margin, status_top,
                        window_bounds.x1 - (3 * ui_margin), status_top + 1},
              "FileSplitterWindow:StatusBar"));
  status_bar_->resize_to_preferred();
  status_bar_->set_resizing_mode(follow_left_right);
  status_bar_->resize_to(window_bounds.x1 - (6 * ui_margin),
                         status_bar_->frame().height());
  status_bar_->set_bar_height(progressbar_height);
  status_bar_->set_bar_color(progress_color);

  // Resize window as needed
  hide_progress_ = line_top + ui_margin;
  show_progress_ = status_bar_->frame().y1 + ui_margin;

  // The width the texts need
  float max_label_len =
      std::max(desc_str_->frame().x1, desc_str2_->frame().x1) +
      (2 * ui_margin * 5);
  max_label_len = std::max({max_label_len,
                            inner_view_->frame().x0 + open_dir_chk_->frame().x1,
                            inner_view_->frame().x0 + create_chk_->frame().x1});
  max_label_len += 2 * ui_margin;
  min_width_ = std::max(max_label_len, 540.0F);
  toggle_window_height(false);
  if (frame().width() < min_width_) {
    resize_to(min_width_, frame().height());
  }

  // Center window on-screen
  center_on_screen();

  // Change focus
  file_path_view_->make_focus(true);
  update_recent_menus();
}

FileSplitterWindow::~FileSplitterWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it)
  (void)app_messenger().send_message(msg_close_file_splitter);
}

bool FileSplitterWindow::quit_requested() {
  // NewGUI port: the question does not wait; the window closes when the split
  // is done (or canceled)
  if (split_in_progress_) {
    if (!quit_now_) {
      auto alert = std::make_unique<widgets::Alert>(
          "Quit", str(s_force_split_close_warning), str(s_dont_force_close),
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

  return Window::quit_requested();
}

void FileSplitterWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_split_now: {
      on_split_now();
      break;
    }

    case msg_answer_force_close: {
      on_answer_force_close(message);
      break;
    }

    case bzr_update_progress: {
      const float delta = message->get_float("delta", 0);
      const int percent =
          (int)std::ceil(100 * ((status_bar_->current_value() + delta) /
                                status_bar_->max_value()));
      BString percent_str;
      percent_str << percent << "%";
      BString text = str(s_splitting_file);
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

    case msg_select_split_file: {
      on_select_split_file();
      break;
    }

    case msg_split_file_selected:
    case msg_tools_file_splitter: {
      on_split_file_selected(message);
      break;
    }

    case msg_select_split_folder: {
      on_select_split_folder();
      break;
    }

    case msg_split_folder_selected: {
      on_split_folder_selected(message);
      break;
    }

    case msg_custom_size: {
      custom_size_view_->set_enabled(true);
      prefix_field_->set_enabled(true);
      update_data();
      break;
    }

    case msg_predefined_size: {
      custom_size_view_->set_text("");
      custom_size_view_->set_enabled(false);
      prefix_field_->set_enabled(false);
      update_data();
      break;
    }

    case msg_update_data:
    case msg_separator_changed: {
      update_data();
      break;
    }

    case msg_recent_split_file: {
      // the path the recent item has (not its label, which may show the name
      // only)
      file_path_view_->set_text(
          message->get_string(recent_split_file_field, ""));
      break;
    }

    case msg_recent_split_dir: {
      folder_path_view_->set_text(
          message->get_string(recent_split_dir_field, ""));
      break;
    }

    case msg_simple_data: {
      on_simple_data(message);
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

    auto* data = new Message('splt');
    (void)data->add_string("file", file_path.Path());
    (void)data->add_string("folder", dir_path.Path());
    (void)data->add_int64("size", (int64)fragment_size_);
    (void)data->add_int32("count", fragment_count_);
    (void)data->add_string("separator", sep_string_.String());
    (void)data->add_pointer("cancel", (const void*)&cancel_);
    (void)data->add_messenger("window", Messenger(this));
    const thread_id thread =
        spawn_thread(splitter, "_splitter", B_NORMAL_PRIORITY, (void*)data);
    if (thread < 0) {
      delete data;
      return;
    }
    resume_thread(thread);
    split_btn_->set_label(str(s_cancel));
    split_in_progress_ = true;
    set_default_button(nullptr);
  } else {
    cancel_ = true;
    split_btn_->set_enabled(false);
  }
}

void FileSplitterWindow::on_answer_force_close(Message* message) {
  if (message->get_int32("which", 0) == 1L && split_in_progress_) {
    cancel_ = true;
    split_btn_->set_enabled(false);
  } else if (!split_in_progress_) {
    (void)post_message(msg_quit_requested);
  }
}

void FileSplitterWindow::on_operation_complete(Message* message) {
  split_in_progress_ = false;
  split_btn_->set_enabled(true);
  set_default_button(split_btn_);
  const status_t result = message->get_int32(result_field, bzr_error);
  first_chunk_name_ =
      std::string(message->get_string("first_chunk", "")).c_str();
  toggle_window_height(false);
  status_bar_->reset();

  std::unique_ptr<widgets::Alert> alert;
  if (result == bzr_done) {
    alert = std::make_unique<widgets::Alert>(
        "Done", str(s_split_success), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::info);
  } else if (result == bzr_cancel) {
    alert = std::make_unique<widgets::Alert>(
        "Cancel", str(s_split_cancel), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::warning);
  } else {
    alert = std::make_unique<widgets::Alert>(
        "Error", str(s_split_error), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::stop);
  }

  if (result == bzr_done && create_chk_->value() == widgets::control_on) {
    create_self_joiner();
  }

  // In case of no-errors with input files and output dirs, save them to
  // recent lists
  BEntry dir_entry;
  dest_dir_.GetEntry(&dir_entry);
  BPath dir_path;
  dir_entry.GetPath(&dir_path);
  if (result == bzr_done || result == bzr_cancel) {
    BPath path;
    file_entry_.GetPath(&path);
    recent_split_files_->add_path(path.Path());
    recent_split_dirs_->add_path(dir_path.Path());
    update_recent_menus();
  }

  split_btn_->set_label(str(s_split));
  alert->set_shortcut(0L, keys::escape);
  (void)widgets::Alert::go(std::move(alert));

  if (open_dir_chk_->value() == widgets::control_on) {
    open_folder(dir_path.Path());
  }

  if (quit_now_ ||
      (result == bzr_done && close_chk_->value() == widgets::control_on)) {
    (void)post_message(msg_quit_requested);
  }
}

void FileSplitterWindow::on_select_split_file() {
  if (file_panel_ == nullptr) {
    file_panel_ = std::make_unique<widgets::FilePanel>(
        widgets::FilePanelMode::open, Messenger(this), std::string_view(),
        widgets::NodeFlavor::file, false,
        std::make_unique<Message>(msg_split_file_selected));
    file_panel_->set_title(str(s_split_file_select_title));
  }
  (void)file_panel_->show();
}

void FileSplitterWindow::on_split_file_selected(Message* message) {
  const std::string path(message->get_string("paths", ""));
  if (path.empty()) {
    return;
  }

  file_path_view_->set_text(path);
  BPath parent_path;
  BPath(path.c_str()).GetParent(&parent_path);
  folder_path_view_->set_text(parent_path.Path());
  update_data();
  if (message->what == msg_tools_file_splitter &&
      custom_size_view_->is_enabled()) {
    custom_size_view_->make_focus(true);
  }
}

void FileSplitterWindow::on_select_split_folder() {
  if (dir_panel_ == nullptr) {
    dir_panel_ = std::make_unique<SelectDirPanel>(
        Messenger(this), std::string_view(),
        std::make_unique<Message>(msg_split_folder_selected));
    dir_panel_->set_button_label(widgets::FilePanelButton::default_button,
                                 str(s_split_folder_select));
    dir_panel_->set_title(str(s_split_folder_select_title));
  }
  (void)dir_panel_->show();
}

void FileSplitterWindow::on_split_folder_selected(Message* message) {
  const std::string path(message->get_string("paths", ""));
  if (!path.empty()) {
    folder_path_view_->set_text(path);
  }
}

void FileSplitterWindow::on_simple_data(Message* message) {
  // Handle drag 'n drop from the file manager (NewGUI: the paths in
  // "paths")
  const std::string path(message->get_string("paths", ""));
  const BEntry entry(path.c_str(), true);
  BPath entry_path;
  entry.GetPath(&entry_path);
  if (entry.IsFile()) {  // File is dropped
    file_path_view_->set_text(entry_path.Path());
  } else if (entry.IsDirectory()) {  // Folder is dropped
    folder_path_view_->set_text(entry_path.Path());
  }
}

void FileSplitterWindow::toggle_window_height(bool expand) {
  // NewGUI port: at once (Haiku's version animated it); the height is fixed by
  // the size limits
  const float height = expand ? show_progress_ : hide_progress_;
  set_size_limits(min_width_, layout::size_unlimited, height, height);
  resize_to(frame().width(), height);
}

int64 FileSplitterWindow::chosen_fragment_size() const {
  // The size of each piece that the user has selected, in bytes
  if (!custom_size_view_->is_enabled()) {
    // Predefined size
    BString size_label = size_pop_up_->find_marked()->label().c_str();
    const int32 index = size_label.FindFirst("-");
    size_label.Truncate(index - 1);
    return bytes_from_string(size_label.String());
  }

  static constexpr std::array<const char*, 4> units = {"bytes", "KiB", "MiB",
                                                       "GiB"};
  BString val;
  val << std::string(custom_size_view_->text()).c_str();
  val << " ";
  const int32 unit = prefix_pop_up_->find_marked_index();
  if (unit >= 0 && std::cmp_less(unit, units.size())) {
    val << units[static_cast<size_t>(unit)];
  }
  return bytes_from_string(val.String());
}

void FileSplitterWindow::show_pieces(off_t size, int64 fragment_size) {
  pieces_str_->set_high_color(black_color);
  if (fragment_size > 0) {
    const int64 no_of_pieces = size / fragment_size;
    if (no_of_pieces <= 0 && !custom_size_view_->text_view()->text().empty()) {
      pieces_str_->set_text(str(s_wrong_split_size));
      pieces_str_->set_high_color(gfx::Color::from_rgba8(210, 0, 0, 255));
    } else if (no_of_pieces > max_fragment_count) {
      pieces_str_->set_text(str(s_too_many_pieces));
      pieces_str_->set_high_color(gfx::Color::from_rgba8(0, 0, 210, 255));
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
    pieces_str_->set_high_color(gfx::Color::from_rgba8(210, 0, 0, 255));
  } else {
    pieces_str_->set_text("-");
  }
}

void FileSplitterWindow::update_data() {
  // Updates the filename entry, folder entry, size and number of pieces display
  // etc
  fragment_count_ = 0;
  fragment_size_ = 0;
  file_entry_.SetTo(std::string(file_path_view_->text()).c_str(), true);
  dest_dir_.SetTo(std::string(folder_path_view_->text()).c_str());
  sep_string_ = std::string(separator_view_->text()).c_str();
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
    size_str_->set_text(size_str.String());

    const int64 fragment_size = chosen_fragment_size();
    fragment_size_ = fragment_size > 0 ? (uint64)fragment_size : 0;

    show_pieces(size, fragment_size);

    status_bar_->set_max_value((float)size);
  } else {
    size_str_->set_text("-");
    pieces_str_->set_text("-");
  }

  split_btn_->set_enabled(split_in_progress_ ||
                          (fragment_count_ > 0 && fragment_size_ > 0 &&
                           dest_dir_.InitCheck() == B_OK &&
                           !separator_view_->text_view()->text().empty()));
}

void FileSplitterWindow::update_recent_menus() {
  recent_split_files_->update_menu(file_menu_, recent_split_file_field,
                                   Messenger());
  recent_split_dirs_->update_menu(folder_menu_, recent_split_dir_field,
                                  Messenger());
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
  std::unique_ptr<Message> data(static_cast<Message*>(arg));
  Messenger window = data->get_messenger("window", Messenger());
  BEntry file_entry(std::string(data->get_string("file", "")).c_str(), true);
  BDirectory dest_dir(std::string(data->get_string("folder", "")).c_str());
  const std::string separator(data->get_string("separator", "_"));
  volatile bool* cancel = message_pointer<volatile bool>(*data, "cancel");

  BString first_chunk_name;
  const status_t result = split_file(
      &file_entry, &dest_dir, &window, (uint64)data->get_int64("size", 0),
      (uint16)data->get_int32("count", 0), separator.c_str(), first_chunk_name,
      cancel);

  Message complete_msg(msg_operation_complete);
  (void)complete_msg.add_int32(result_field, result);
  (void)complete_msg.add_string("first_chunk", first_chunk_name.String());
  (void)window.send_message(complete_msg);
  return result;
}

}  // namespace beezer_app
