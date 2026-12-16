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

#include <beezer/prefs_window.hpp>

#include <beezer/bevel_view.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/prefs_list_item.hpp>
#include <beezer/prefs_view.hpp>
#include <beezer/prefs_view_add.hpp>
#include <beezer/prefs_view_extract.hpp>
#include <beezer/prefs_view_interface.hpp>
#include <beezer/prefs_view_misc.hpp>
#include <beezer/prefs_view_paths.hpp>
#include <beezer/prefs_view_recent.hpp>
#include <beezer/prefs_view_state.hpp>
#include <beezer/prefs_view_windows.hpp>
#include <beezer/ui_constants.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace beezer_app {

PrefsWindow::PrefsWindow()
    : Window(gfx::Rect{0, 0, 621, 421}, str(s_preferences_title),
             WindowLook::titled, WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::not_resizable) {
  add_controls();

  std::vector<std::unique_ptr<PrefsView>> panels;
  panels.push_back(std::make_unique<PrefsViewExtract>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewAdd>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewState>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewWindows>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewPaths>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewRecent>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewInterface>(panel_frame_));
  panels.push_back(std::make_unique<PrefsViewMisc>(panel_frame_));

  for (std::unique_ptr<PrefsView>& panel : panels) {
    PrefsView* pref_panel = panel.get();
    pref_panel->load();
    back_view_->add_child(std::move(panel));
    pref_panel->hide();
    list_view_->add_item(std::make_unique<PrefsListItem>(pref_panel->title(),
                                                         pref_panel->bitmap()));
    panel_list_.push_back(pref_panel);
  }

  // Critical order
  list_view_->set_selection_message(
      std::make_unique<Message>(msg_prefs_panel_selected));
  set_active_panel(panel_list_.front());
  const int32 index =
      std::clamp<int32>(prefs_misc().find_int8_def(pf_pref_panel_index, 0), 0,
                        (int32)panel_list_.size() - 1);
  list_view_->select(index, false);
  list_view_->scroll_to_selection();

  // Center window on-screen
  center_on_screen();

  // Restore from prefs
  if (prefs_windows().find_bool_def(pf_prefs_wnd, true)) {
    if (auto frame = prefs_windows().find_rect(pf_prefs_wnd_frame)) {
      move_to({frame->x0, frame->y0});
    }
  }
}

PrefsWindow::~PrefsWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it)
  (void)app_messenger().send_message(msg_close_prefs);
}

bool PrefsWindow::quit_requested() {
  (void)prefs_misc().set_int8(
      pf_pref_panel_index,
      (int8)std::max<int32>(list_view_->current_selection(0), 0));
  if (prefs_windows().find_bool_def(pf_prefs_wnd, true)) {
    (void)prefs_windows().set_rect(pf_prefs_wnd_frame, frame());
  }
  prefs_misc().write_prefs();
  prefs_windows().write_prefs();
  return Window::quit_requested();
}

void PrefsWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_prefs_panel_selected: {
      const int32 selected_item = list_view_->current_selection();
      if (selected_item >= 0L &&
          std::cmp_less(selected_item, panel_list_.size())) {
        PrefsView* selected_panel =
            panel_list_[static_cast<size_t>(selected_item)];
        if (current_panel_ != selected_panel) {
          set_active_panel(selected_panel);
        }
      } else if (current_panel_ != nullptr) {
        // Restore selection as user has deselected
        auto found = std::ranges::find(panel_list_, current_panel_);
        list_view_->select((int32)(found - panel_list_.begin()));
        list_view_->scroll_to_selection();
      }
      break;
    }

    case msg_save_prefs: {
      for (PrefsView* panel : panel_list_) {
        panel->save();
      }

      (void)post_message(msg_quit_requested);
      break;
    }

    case msg_prefs_help: {
      (void)app_messenger().send_message(*message);
      break;
    }

    case msg_revert: {
      current_panel_->load();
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

void PrefsWindow::set_active_panel(PrefsView* active_panel) {
  // NewGUI port: no panel is active yet when the constructor shows the first
  // one (Haiku's version assigned it beforehand, only to hide it here)
  if (current_panel_ != nullptr) {
    current_panel_->hide();
  }
  current_panel_ = active_panel;

  BString desc_text = current_panel_->title();
  desc_text << '\n' << current_panel_->description();
  if (desc_text_view_->text() != desc_text.String()) {
    auto tlen = (int32)strlen(current_panel_->title());
    desc_text_view_->set_text(desc_text.String());
    const text::Font bold = text::Font::bold();
    const text::Font plain = text::Font::plain();
    desc_text_view_->set_font_and_color(0, tlen, &bold, text::font_all,
                                        &deep_red_color);
    desc_text_view_->set_font_and_color(tlen, desc_text.Length(), &plain,
                                        text::font_all, &black_color);
  }

  current_panel_->show();
}

void PrefsWindow::add_controls() {
  auto back_view =
      std::make_unique<BevelView>(bounds(), "PrefsWindow:backView", bt_outset,
                                  follow_all, ViewFlag::will_draw);
  back_view_ = back_view.get();
  back_view_->set_view_color(background_color);
  add_child(std::move(back_view));

  const float margin = ui_margin + 2;
  const float max_width = 140;
  const gfx::Rect window_bounds = bounds();
  text::FontHeight fnt_ht{};
  text::FontHeight bold_fnt_ht{};
  text::Font::plain().get_height(&fnt_ht);
  text::Font::bold().get_height(&bold_fnt_ht);
  const float total_height = fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading +
                             bold_fnt_ht.ascent + bold_fnt_ht.descent +
                             bold_fnt_ht.leading + 8;

  // The list of pages
  auto list_view = std::make_unique<widgets::ListView>(
      gfx::Rect{margin, margin, max_width, window_bounds.y1 - margin},
      "PrefsWindow:listView", widgets::ListViewType::single_selection,
      follow_left_top, ViewFlag::will_draw | ViewFlag::navigable);
  list_view_ = list_view.get();
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "PrefsWindow:scrollView", std::move(list_view), follow_left_top,
      ViewFlag::will_draw, false, true, BorderStyle::fancy);
  const gfx::Rect scroll_frame = scroll_view->frame();
  back_view_->add_child(std::move(scroll_view));

  // The page's title and description
  auto desc_view_decor = std::make_unique<BevelView>(
      gfx::Rect{scroll_frame.x1 + margin, margin, window_bounds.x1 - margin,
                margin + total_height + (float)bt_deep_thickness},
      "PrefsWindow:descViewDecor", bt_deep, follow_left_top,
      ViewFlag::will_draw);
  const float border = desc_view_decor->edge_thickness();
  const gfx::Rect decor_frame = desc_view_decor->frame();
  auto desc_text_view = std::make_unique<widgets::TextView>(
      gfx::Rect{border, border, decor_frame.width() - border,
                decor_frame.height() - border},
      "PrefsWindow:descTextView",
      gfx::Rect{2, 2, decor_frame.width() - (2 * border) - 4, 0},
      follow_left_top, ViewFlag::will_draw);
  desc_text_view_ = desc_text_view.get();
  desc_text_view_->set_view_color(gfx::Color::from_rgba8(255, 252, 232, 255));
  desc_text_view_->set_stylable(true);
  desc_text_view_->make_editable(false);
  desc_text_view_->make_selectable(false);
  desc_view_decor->add_child(std::move(desc_text_view));
  back_view_->add_child(std::move(desc_view_decor));

  panel_frame_ = gfx::Rect{scroll_frame.x1 + margin, decor_frame.y1 + margin,
                           window_bounds.x1 - margin,
                           scroll_frame.y1 - button_height - margin};

  // The buttons
  const float button_top = window_bounds.y1 - button_height - margin;
  float left = scroll_frame.x1 + margin;
  auto discard_btn = std::make_unique<widgets::Button>(
      gfx::Rect{left, button_top, left + button_width,
                window_bounds.y1 - margin},
      "PrefsWindow:discardBtn", str(s_prefs_discard),
      std::make_unique<Message>(msg_quit_requested));
  left += button_width + margin;
  auto save_btn = std::make_unique<widgets::Button>(
      gfx::Rect{left, button_top, left + button_width,
                window_bounds.y1 - margin},
      "PrefsWindow:saveBtn", str(s_prefs_save),
      std::make_unique<Message>(msg_save_prefs));
  auto help_btn = std::make_unique<widgets::Button>(
      gfx::Rect{window_bounds.x1 - margin - button_width, button_top,
                window_bounds.x1 - margin, window_bounds.y1 - margin},
      "PrefsWindow:helpBtn", str(s_help),
      std::make_unique<Message>(msg_prefs_help));
  back_view_->add_child(std::move(save_btn));
  back_view_->add_child(std::move(discard_btn));
  back_view_->add_child(std::move(help_btn));
}

}  // namespace beezer_app
