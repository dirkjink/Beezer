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

#include <beezer/prefs_view_interface.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/local_utils.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/prefs_view.hpp>
#include <beezer/ui_constants.hpp>

#include <Errors.h>
#include <File.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/color_control.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>

#include <fcntl.h>

namespace beezer_app {

constexpr uint32 msg_color_change = 'clch';
constexpr uint32 msg_item_change = 'itch';

namespace {

// The main window's settings file (settings_mainwindow): this page shows and
// changes some of its defaults, the rest stays (Haiku's version read and wrote
// it the same way)
BString main_window_settings_path() {
  BString path = settings_directory();
  path << "/" << settings_mainwindow;
  return path;
}

Message read_main_window_settings() {
  Message msg;
  BFile file(main_window_settings_path().String(), B_READ_ONLY);
  off_t size = 0;
  if (file.InitCheck() == B_OK && file.GetSize(&size) == B_OK && size > 0 &&
      size < 1024L * 1024L) {
    std::vector<std::byte> data((size_t)size);
    if (std::cmp_equal(file.Read(data.data(), data.size()), data.size())) {
      (void)msg.unflatten(data);
    }
  }
  return msg;
}

}  // namespace

PrefsViewInterface::PrefsViewInterface(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_interface),
                str(s_prefs_desc_interface)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs_Interface", 20, 20));
  render();
}

void PrefsViewInterface::render() {
  auto section = [this](float top, const char* text) {
    auto view = std::make_unique<widgets::Label>(
        gfx::Rect{margin_, top, margin_ + 1, top + 1}, "", text);
    view->set_font(section_font_);
    view->resize_to_preferred();
    return add(std::move(view));
  };
  auto check_box = [this](float left, float top, const char* name,
                          const char* label) {
    auto box = std::make_unique<widgets::CheckBox>(
        gfx::Rect{left, top, left + 1, top + 1}, name, label, nullptr);
    box->resize_to_preferred();
    return add(std::move(box));
  };

  full_length_bars_chk_ =
      check_box(margin_, margin_, "PrefsViewInterface:fullLenBars",
                str(s_prefs_interface_fullbars));
  widgets::Label* color_str_view =
      section(full_length_bars_chk_->frame().y1 + margin_ + (2 * v_gap_),
              str(s_prefs_interface_colors));

  // The color well: the chosen color in a frame
  const float top = color_str_view->frame().y1 + margin_;
  auto outer_view = std::make_unique<BevelView>(
      gfx::Rect{3 * margin_, top, (3 * margin_) + 31, top + 31},
      "PrefsViewInterface:outerView", bt_deep, follow_left_top,
      ViewFlag::will_draw);
  const float boundary = outer_view->edge_thickness();
  const gfx::Rect outer_frame = outer_view->frame();
  auto color_well = std::make_unique<View>(
      gfx::Rect{boundary, boundary, outer_frame.width() - boundary,
                outer_frame.height() - boundary},
      "PrefsViewInterface:colorWell", follow_left_top, ViewFlag::will_draw);
  color_well_ = color_well.get();
  color_well_->set_view_color(black_color);
  outer_view->add_child(std::move(color_well));
  add(std::move(outer_view));

  // Which color the control sets
  auto color_pop_up = std::make_unique<widgets::PopUpMenu>("");
  color_pop_up_ = color_pop_up.get();
  color_pop_up_->add_item(std::make_unique<widgets::MenuItem>(
      str(s_prefs_interface_actfore),
      std::make_unique<Message>(msg_item_change)));
  color_pop_up_->add_item(std::make_unique<widgets::MenuItem>(
      str(s_prefs_interface_actback),
      std::make_unique<Message>(msg_item_change)));
  color_pop_up_->set_label_from_marked(true);
  color_field_ = add(std::make_unique<widgets::MenuField>(
      gfx::Rect{outer_frame.x1 + (3 * margin_), outer_frame.y0 + 2,
                bounds().x1 - margin_, outer_frame.y0 + 3},
      "PrefsViewInterface:colorField", "", std::move(color_pop_up)));
  color_field_->set_divider(0);
  color_field_->resize_to_preferred();

  auto color_control = std::make_unique<widgets::ColorControl>(
      gfx::Point{
          3 * margin_,
          std::max(color_field_->frame().y1, outer_frame.y1) + margin_ + 2},
      widgets::ColorControlLayout::cells32x8, 8,
      "PrefsViewInterface:colorControl",
      std::make_unique<Message>(msg_color_change));
  color_control_ = add(std::move(color_control));

  // The main window's defaults
  widgets::Label* def_str_view =
      section(color_control_->frame().y1 + (2 * margin_) + (2 * v_gap_),
              str(s_prefs_interface_defaults));
  toolbar_chk_ = check_box(3 * margin_, def_str_view->frame().y1 + v_gap_,
                           "PrefsViewInterface:toolbarChk",
                           str(s_prefs_interface_toolbar));
  infobar_chk_ = check_box(3 * margin_, toolbar_chk_->frame().y1 + v_gap_,
                           "PrefsViewInterface:infoBarChk",
                           str(s_prefs_interface_infobar));
  action_log_chk_ = check_box(3 * margin_, infobar_chk_->frame().y1 + v_gap_,
                              "PrefsViewInterface:actionLogChk",
                              str(s_prefs_interface_action_log));

  auto folding_pop_up = std::make_unique<widgets::PopUpMenu>("");
  folding_pop_up_ = folding_pop_up.get();
  for (const char* label :
       {str(s_settings_folding_none), str(s_settings_folding_one),
        str(s_settings_folding_two), str(s_settings_folding_all)}) {
    folding_pop_up_->add_item(
        std::make_unique<widgets::MenuItem>(label, nullptr));
  }
  folding_pop_up_->item_at(3)->set_marked(true);
  float max_w = std::max({string_width(str(s_prefs_interface_infobar)),
                          string_width(str(s_prefs_interface_toolbar)),
                          string_width(str(s_prefs_interface_action_log))});
  max_w += 5 * margin_ + 30;
  const gfx::Rect toolbar_frame = toolbar_chk_->frame();
  folding_field_ = add(std::make_unique<widgets::MenuField>(
      gfx::Rect{toolbar_frame.x0 + max_w, toolbar_frame.y0,
                bounds().x1 - margin_, toolbar_frame.y0 + 1},
      "PrefsViewInterface:foldingField", str(s_prefs_interface_folding),
      std::move(folding_pop_up)));
  folding_field_->set_divider(string_width(str(s_prefs_interface_folding)) +
                              10);
  folding_field_->resize_to_preferred();
  add_revert_button();
}

void PrefsViewInterface::save() {
  (void)prefs_interface().set_bool(pf_full_length_bars,
                                   is_checked(full_length_bars_chk_));
  prefs_interface().set_color(pf_act_fore, act_fore_);
  prefs_interface().set_color(pf_act_back, act_back_);
  (void)prefs_interface().set_int16(pf_color_index,
                                    (int16)color_pop_up_->find_marked_index());
  prefs_interface().write_prefs();

  // A sort of hack: the main window's settings file gets the defaults of this
  // page, its other fields (such as Window size and position, columns etc.)
  // remain unchanged
  Message msg = read_main_window_settings();
  (void)msg.set_bool(tool_bar_field, is_checked(toolbar_chk_));
  (void)msg.set_bool(info_bar_field, is_checked(infobar_chk_));
  (void)msg.set_bool(splitter_field, is_checked(action_log_chk_));
  (void)msg.set_int8(folding_field, (int8)folding_pop_up_->find_marked_index());
  if (auto flattened = msg.flatten()) {
    BFile write_file(main_window_settings_path().String(),
                     B_ERASE_FILE | B_CREATE_FILE | B_READ_WRITE);
    (void)write_file.Write(flattened->data(), flattened->size());
  }
}

void PrefsViewInterface::load() {
  full_length_bars_chk_->set_value(static_cast<int32>(
      prefs_interface().find_bool_def(pf_full_length_bars, false)));
  if (widgets::MenuItem* item = color_pop_up_->item_at(
          prefs_interface().find_int16_def(pf_color_index, 0))) {
    item->set_marked(true);
  }
  act_fore_ = prefs_interface().find_color_def(pf_act_fore, active_fore_color);
  act_back_ =
      prefs_interface().find_color_def(pf_act_back, active_select_color);
  if (widgets::MenuItem* item = color_pop_up_->find_marked()) {
    update_color_control(item);
  }

  // The main window's defaults from its settings file
  const Message msg = read_main_window_settings();
  toolbar_chk_->set_value(
      static_cast<int32>(msg.get_bool(tool_bar_field, true)));
  infobar_chk_->set_value(
      static_cast<int32>(msg.get_bool(info_bar_field, true)));
  action_log_chk_->set_value(
      static_cast<int32>(msg.get_bool(splitter_field, true)));
  if (widgets::MenuItem* item =
          folding_pop_up_->item_at(msg.get_int8(folding_field, 3))) {
    item->set_marked(true);
  }
}

void PrefsViewInterface::attached_to_window() {
  color_control_->set_target(Messenger(this));
  color_pop_up_->set_target_for_items(Messenger(this));
  PrefsView::attached_to_window();
}

void PrefsViewInterface::message_received(Message* message) {
  switch (message->what) {
    case msg_color_change: {
      widgets::MenuItem* item = color_pop_up_->find_marked();
      if (item == nullptr) {
        break;
      }

      if (item->label() == str(s_prefs_interface_actfore)) {
        act_fore_ = color_control_->value_as_color();
      } else if (item->label() == str(s_prefs_interface_actback)) {
        act_back_ = color_control_->value_as_color();
      }
      update_color_well();
      break;
    }

    case msg_item_change: {
      // the menu's item (on this window's thread)
      auto* item = message_pointer<widgets::MenuItem>(*message, "source");
      if (item != nullptr) {
        update_color_control(item);
      }
      break;
    }

    default:
      PrefsView::message_received(message);
      break;
  }
}

void PrefsViewInterface::update_color_well() {
  color_well_->set_view_color(color_control_->value_as_color());
  color_well_->invalidate();
}

void PrefsViewInterface::update_color_control(widgets::MenuItem* item) {
  if (item->label() == str(s_prefs_interface_actfore)) {
    color_control_->set_value(act_fore_);
  } else if (item->label() == str(s_prefs_interface_actback)) {
    color_control_->set_value(act_back_);
  }
  update_color_well();
}

}  // namespace beezer_app
