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

#include <beezer/prefs_view_paths.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/image_button.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/prefs_view.hpp>
#include <beezer/ui_constants.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/shared.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/file_panel.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/radio_button.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/string_item.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

constexpr uint32 msg_path_selected = 'pths';
constexpr uint32 msg_select_open_path = 'sopp';
constexpr uint32 msg_select_add_path = 'sadp';
constexpr uint32 msg_select_extract_path = 'setp';
constexpr uint32 msg_use_dir = 'used';
constexpr uint32 msg_ark_dir = 'arkd';
constexpr uint32 msg_add_clicked = 'addd';
constexpr uint32 msg_remove_clicked = 'remc';

// NewGUI port: which control the chosen folder goes to (Haiku's version had
// pointers in the panel's message): the command that asked for it
const char* const path_target = "bzr:path_target";

PrefsViewPaths::PrefsViewPaths(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_paths), str(s_prefs_desc_paths)) {
  set_bitmap(
      BitmapPool::load_system_vector("application/x-vnd.Be-directory", 20, 20));
  render();
}

void PrefsViewPaths::render() {
  const float right = bounds().x1;
  auto section = [this](float left, float top, const char* text) {
    auto view = std::make_unique<widgets::Label>(
        gfx::Rect{left, top, left + 1, top + 1}, "", text);
    view->set_font(section_font_);
    view->resize_to_preferred();
    return add(std::move(view));
  };

  widgets::Label* default_str_view =
      section(margin_, margin_, str(s_prefs_paths_default));

  float divider = std::max({string_width(str(s_prefs_paths_open)),
                            string_width(str(s_prefs_paths_add)),
                            string_width(str(s_prefs_paths_extract))}) +
                  8;
  BString button_text = str(s_prefs_paths_select);
  button_text << "...";
  float field_right = right - (2 * margin_) - button_width;

  // A text field for a folder with its "Select..." button
  auto make_path_field = [&](float left, float top, const char* name,
                             const char* label, uint32 command,
                             widgets::Button** button) {
    auto control = std::make_unique<widgets::TextField>(
        gfx::Rect{left, top, field_right, top + 1}, name,
        label != nullptr ? label : "", "", nullptr);
    if (label != nullptr) {
      control->set_divider(divider);
      control->set_alignment(layout::HorizontalAlignment::right,
                             layout::HorizontalAlignment::left);
    } else {
      control->set_divider(0);
    }
    control->text_view()->disallow_char(keys::insert);
    widgets::TextField* added = add(std::move(control));
    const gfx::Rect frame = added->frame();
    *button = add(std::make_unique<widgets::Button>(
        gfx::Rect{frame.x1 + margin_, frame.y0 - 4,
                  frame.x1 + margin_ + button_width,
                  frame.y0 - 4 + button_height},
        std::string(name) + "Btn", button_text.String(),
        std::make_unique<Message>(command)));
    return added;
  };

  open_path_view_ =
      make_path_field(3 * margin_, default_str_view->frame().y1 + v_gap_ + 6,
                      "PrefsViewPaths:openPathView", str(s_prefs_paths_open),
                      msg_select_open_path, &open_path_btn_);
  add_path_view_ =
      make_path_field(3 * margin_, open_path_view_->frame().y1 + v_gap_ + 6,
                      "PrefsViewPaths:addPathView", str(s_prefs_paths_add),
                      msg_select_add_path, &add_path_btn_);

  // Where to extract: beside the archive or in a folder
  float top = add_path_view_->frame().y1 + (2 * v_gap_) + 10;
  auto extract_str_view = std::make_unique<widgets::Label>(
      gfx::Rect{3 * margin_, top, (3 * margin_) + 1, top + 1},
      "PrefsViewPaths:extractStrView", str(s_prefs_paths_extract));
  extract_str_view->resize_to_preferred();
  widgets::Label* extract_str = add(std::move(extract_str_view));

  top = extract_str->frame().y1 + v_gap_;
  const float left = extract_str->frame().x0 + (3 * margin_);
  auto ark_dir_opt = std::make_unique<widgets::RadioButton>(
      gfx::Rect{left, top, left + 1, top + 1}, "PrefsViewPaths:arkDirOpt",
      str(s_prefs_paths_arkdir), std::make_unique<Message>(msg_ark_dir));
  ark_dir_opt->resize_to_preferred();
  ark_dir_opt_ = add(std::move(ark_dir_opt));
  top = ark_dir_opt_->frame().y1 + v_gap_ + 1;
  auto use_dir_opt = std::make_unique<widgets::RadioButton>(
      gfx::Rect{left, top, left + 1, top + 1}, "PrefsViewPaths:useDirOpt",
      str(s_prefs_paths_usedir), std::make_unique<Message>(msg_use_dir));
  use_dir_opt->resize_to_preferred();
  use_dir_opt_ = add(std::move(use_dir_opt));
  use_dir_opt_->set_value(widgets::control_on);

  const float extract_left =
      std::max(use_dir_opt_->frame().x1 + 4, (3 * margin_) + divider);
  extract_path_view_ = make_path_field(
      extract_left, use_dir_opt_->frame().y0, "PrefsViewPaths:extractPathView",
      nullptr, msg_select_extract_path, &extract_path_btn_);

  // The favorite paths
  widgets::Label* fav_str_view = section(
      default_str_view->frame().x0,
      std::max(extract_path_view_->frame().y1, use_dir_opt_->frame().y1) +
          margin_ + v_gap_ + 8,
      str(s_prefs_paths_favorite));

  auto gen_chk = std::make_unique<widgets::CheckBox>(
      gfx::Rect{3 * margin_, 0, (3 * margin_) + 1, 1}, "PrefsViewPaths:genChk",
      str(s_prefs_paths_generate), nullptr);
  gen_chk->resize_to_preferred();
  const float gen_height = gen_chk->frame().height();

  const float scroll_bar = 14;
  const float list_top = fav_str_view->frame().y1 + v_gap_ + margin_;
  const float list_bottom = bounds().y1 - margin_ - scroll_bar - gen_height - 6;
  auto fav_list_view = std::make_unique<widgets::ListView>(
      gfx::Rect{5 * margin_, list_top, field_right - scroll_bar - margin_,
                std::max(list_bottom, list_top + 20)},
      "PrefsViewPaths:favListView", widgets::ListViewType::single_selection,
      follow_left_top,
      ViewFlag::will_draw | ViewFlag::navigable | ViewFlag::frame_events);
  fav_list_view_ = fav_list_view.get();
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "PrefsViewPaths:scrollView", std::move(fav_list_view), follow_left_top,
      ViewFlag::will_draw | ViewFlag::frame_events, true, true,
      BorderStyle::fancy);
  const gfx::Rect scroll_frame = scroll_view->frame();
  add(std::move(scroll_view));

  gen_chk->move_to({gen_chk->frame().x0, scroll_frame.y1 + v_gap_ + 4});
  gen_chk_ = add(std::move(gen_chk));

  // Adding and removing favorites
  auto add_btn = std::make_unique<ImageButton>(
      gfx::Rect{scroll_frame.x1 + margin_, scroll_frame.y0 + 1,
                scroll_frame.x1 + margin_ + 21, scroll_frame.y0 + 22},
      "PrefsViewPaths:addBnt", nullptr,
      BitmapPool::load_app_vector("Img:PlusSign", 20, 20), nullptr,
      std::make_unique<Message>(msg_add_clicked), false,
      view_color().value_or(background_color), below_icon, true, true, true);
  add_btn_ = add(std::move(add_btn));
  const gfx::Rect add_frame = add_btn_->frame();
  auto remove_btn = std::make_unique<ImageButton>(
      gfx::Rect{add_frame.x0, add_frame.y1 + (2 * margin_) - 3, add_frame.x1,
                add_frame.y1 + (2 * margin_) - 3 + 21},
      "PrefsViewPaths:removeBtn", nullptr,
      BitmapPool::load_app_vector("Img:MinusSign", 20, 20), nullptr,
      std::make_unique<Message>(msg_remove_clicked), false,
      view_color().value_or(background_color), below_icon, true, true, true);
  remove_btn_ = add(std::move(remove_btn));
  add_revert_button();
}

void PrefsViewPaths::save() {
  (void)prefs_paths().set_string(pf_def_open_path, open_path_view_->text());
  (void)prefs_paths().set_string(pf_def_add_path, add_path_view_->text());
  (void)prefs_paths().set_string(pf_def_extract_path,
                                 extract_path_view_->text());
  (void)prefs_paths().set_bool(pf_use_ark_dir,
                               ark_dir_opt_->value() == widgets::control_on);

  Message fav_path_msg('fav!');
  for (int32 i = 0; i < fav_list_view_->count_items(); i++) {
    (void)fav_path_msg.add_string(
        path_field,
        dynamic_cast<widgets::StringItem*>(fav_list_view_->item_at(i))->text());
  }
  (void)prefs_paths().remove_name(pf_fav_paths_msg);
  (void)prefs_paths().add_message(pf_fav_paths_msg, fav_path_msg);
  (void)prefs_paths().set_bool(pf_gen_path, is_checked(gen_chk_));
  prefs_paths().write_prefs();
}

void PrefsViewPaths::load() {
  open_path_view_->set_text(prefs_paths().get_string(pf_def_open_path, ""));
  add_path_view_->set_text(prefs_paths().get_string(pf_def_add_path, ""));
  extract_path_view_->set_text(
      prefs_paths().get_string(pf_def_extract_path, ""));

  if (prefs_paths().has_bool(pf_use_ark_dir)) {
    const bool use_ark_dir = prefs_paths().get_bool(pf_use_ark_dir, false);
    if (use_ark_dir) {
      ark_dir_opt_->set_value(widgets::control_on);
    } else {
      use_dir_opt_->set_value(widgets::control_on);
    }
    toggle_extract_path_view(!use_ark_dir);
  }

  if (auto fav_path_msg = prefs_paths().find_message(pf_fav_paths_msg)) {
    fav_list_view_->make_empty();
    for (int32 i = 0; auto path = fav_path_msg->find_string(path_field, i);
         i++) {
      fav_list_view_->add_item(std::make_unique<widgets::StringItem>(*path));
    }
  }

  gen_chk_->set_value(
      static_cast<int32>(prefs_paths().find_bool_def(pf_gen_path, true)));
}

void PrefsViewPaths::attached_to_window() {
  const Messenger self(this);
  open_path_btn_->set_target(self);
  add_path_btn_->set_target(self);
  extract_path_btn_->set_target(self);
  ark_dir_opt_->set_target(self);
  use_dir_opt_->set_target(self);
  add_btn_->set_target(this);
  remove_btn_->set_target(this);
  PrefsView::attached_to_window();
}

void PrefsViewPaths::message_received(Message* message) {
  switch (message->what) {
    case msg_select_open_path:
    case msg_select_add_path:
    case msg_select_extract_path:
    case msg_add_clicked: {
      on_select_open_path(message);
      break;
    }

    case msg_path_selected: {
      on_path_selected(message);
      break;
    }

    case msg_use_dir: {
      toggle_extract_path_view(true);
      break;
    }

    case msg_ark_dir: {
      toggle_extract_path_view(false);
      break;
    }

    case msg_remove_clicked: {
      on_remove_clicked();
      break;
    }

    default:
      PrefsView::message_received(message);
      break;
  }
}

void PrefsViewPaths::on_select_open_path(Message* message) {
  // NewGUI port: the system's folder dialog
  if (open_panel_ == nullptr) {
    open_panel_ = std::make_unique<widgets::FilePanel>(
        widgets::FilePanelMode::open, Messenger(this), std::string_view(),
        widgets::NodeFlavor::directory, false);
    open_panel_->set_button_label(widgets::FilePanelButton::default_button,
                                  str(s_prefs_paths_select));
  }

  const char* title = str(s_prefs_paths_fav_title);
  if (message->what == msg_select_open_path) {
    title = str(s_prefs_paths_open_title);
  } else if (message->what == msg_select_add_path) {
    title = str(s_prefs_paths_add_title);
  } else if (message->what == msg_select_extract_path) {
    title = str(s_prefs_paths_extract_title);
  }

  auto panel_message = std::make_unique<Message>(msg_path_selected);
  (void)panel_message->add_int32(path_target, (int32)message->what);
  open_panel_->set_message(std::move(panel_message));
  open_panel_->set_title(title);
  (void)open_panel_->show();
}

void PrefsViewPaths::on_path_selected(Message* message) {
  const std::string path(message->get_string("paths", ""));
  if (path.empty()) {
    return;
  }

  switch ((uint32)message->get_int32(path_target, 0)) {
    case msg_select_open_path:
      open_path_view_->set_text(path);
      break;
    case msg_select_add_path:
      add_path_view_->set_text(path);
      break;
    case msg_select_extract_path:
      extract_path_view_->set_text(path);
      break;
    case msg_add_clicked: {
      // check if the path is already not there in the list, only then add
      // it
      for (int32 i = 0; i < fav_list_view_->count_items(); i++) {
        if (dynamic_cast<widgets::StringItem*>(fav_list_view_->item_at(i))
                ->text() == path) {
          BString err_string = str(s_prefs_paths_not_unique);
          err_string.ReplaceAll("%s", path.c_str());
          auto err_alert = std::make_unique<widgets::Alert>(
              "error", err_string.String(), str(s_ok));
          err_alert->set_shortcut(0L, keys::escape);
          (void)widgets::Alert::go(std::move(err_alert));
          return;
        }
      }

      const int32 sel_index = fav_list_view_->current_selection(0L);
      if (sel_index >= 0) {
        fav_list_view_->add_item(std::make_unique<widgets::StringItem>(path),
                                 sel_index);
      } else {
        fav_list_view_->add_item(std::make_unique<widgets::StringItem>(path));
      }
      break;
    }
    default:
      break;
  }
}

void PrefsViewPaths::on_remove_clicked() {
  const int32 sel_index = fav_list_view_->current_selection(0L);
  if (sel_index >= 0L) {
    (void)fav_list_view_->remove_item(sel_index);
    if (fav_list_view_->count_items() - 1 >= sel_index) {
      fav_list_view_->select(sel_index, false);
    } else if (fav_list_view_->count_items() > 0) {
      fav_list_view_->select(fav_list_view_->count_items() - 1, false);
    }
  }
}

void PrefsViewPaths::toggle_extract_path_view(bool enable) {
  extract_path_view_->set_enabled(enable);
  extract_path_btn_->set_enabled(enable);
}

}  // namespace beezer_app
