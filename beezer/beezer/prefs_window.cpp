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
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace beezer_app {

PrefsWindow::PrefsWindow()
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 621, .y1 = 421},
              str(s_preferences_title), BWindowLook::Titled,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::NotResizable) {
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
    back_view_->AddChild(std::move(panel));
    pref_panel->Hide();
    list_view_->AddItem(std::make_unique<PrefsListItem>(pref_panel->title(),
                                                        pref_panel->bitmap()));
    panel_list_.push_back(pref_panel);
  }

  // Critical order
  list_view_->SetSelectionMessage(
      std::make_unique<BMessage>(msg_prefs_panel_selected));
  set_active_panel(panel_list_.front());
  const int32 index =
      std::clamp<int32>(prefs_misc().find_int8_def(pf_pref_panel_index, 0), 0,
                        (int32)panel_list_.size() - 1);
  list_view_->Select(index, false);
  list_view_->ScrollToSelection();

  // Center window on-screen
  CenterOnScreen();

  // Restore from prefs
  if (prefs_windows().find_bool_def(pf_prefs_wnd, true)) {
    if (auto frame = prefs_windows().FindRect(pf_prefs_wnd_frame)) {
      MoveTo({.x = frame->x0, .y = frame->y0});
    }
  }
}

PrefsWindow::~PrefsWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it)
  (void)AppMessenger().SendMessage(msg_close_prefs);
}

bool PrefsWindow::QuitRequested() {
  (void)prefs_misc().SetInt8(
      pf_pref_panel_index,
      (int8)std::max<int32>(list_view_->CurrentSelection(0), 0));
  if (prefs_windows().find_bool_def(pf_prefs_wnd, true)) {
    (void)prefs_windows().SetRect(pf_prefs_wnd_frame, Frame());
  }
  prefs_misc().write_prefs();
  prefs_windows().write_prefs();
  return BWindow::QuitRequested();
}

void PrefsWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case msg_prefs_panel_selected: {
      const int32 selected_item = list_view_->CurrentSelection();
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
        list_view_->Select((int32)(found - panel_list_.begin()));
        list_view_->ScrollToSelection();
      }
      break;
    }

    case msg_save_prefs: {
      for (PrefsView* panel : panel_list_) {
        panel->save();
      }

      (void)PostMessage(kQuitRequested);
      break;
    }

    case msg_prefs_help: {
      (void)AppMessenger().SendMessage(*message);
      break;
    }

    case msg_revert: {
      current_panel_->load();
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

void PrefsWindow::set_active_panel(PrefsView* active_panel) {
  // NewGUI port: no panel is active yet when the constructor shows the first
  // one (Haiku's version assigned it beforehand, only to hide it here)
  if (current_panel_ != nullptr) {
    current_panel_->Hide();
  }
  current_panel_ = active_panel;

  BString desc_text = current_panel_->title();
  desc_text << '\n' << current_panel_->description();
  if (desc_text_view_->Text() != desc_text.String()) {
    auto tlen = (int32)strlen(current_panel_->title());
    desc_text_view_->SetText(desc_text.String());
    const BFont bold = BFont::Bold();
    const BFont plain = BFont::Plain();
    desc_text_view_->SetFontAndColor(0, tlen, &bold, kFontAll, &deep_red_color);
    desc_text_view_->SetFontAndColor(tlen, desc_text.Length(), &plain, kFontAll,
                                     &black_color);
  }

  current_panel_->Show();
}

void PrefsWindow::add_controls() {
  auto back_view =
      std::make_unique<BevelView>(Bounds(), "PrefsWindow:backView", bt_outset,
                                  kFollowAll, BViewFlag::WillDraw);
  back_view_ = back_view.get();
  back_view_->SetViewColor(background_color);
  AddChild(std::move(back_view));

  const float margin = ui_margin + 2;
  const float max_width = 140;
  const gfx::Rect bounds = Bounds();
  FontHeight fnt_ht{};
  FontHeight bold_fnt_ht{};
  BFont::Plain().GetHeight(&fnt_ht);
  BFont::Bold().GetHeight(&bold_fnt_ht);
  const float total_height = fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading +
                             bold_fnt_ht.ascent + bold_fnt_ht.descent +
                             bold_fnt_ht.leading + 8;

  // The list of pages
  auto list_view = std::make_unique<BListView>(
      gfx::Rect{.x0 = margin,
                .y0 = margin,
                .x1 = max_width,
                .y1 = bounds.y1 - margin},
      "PrefsWindow:listView", BListViewType::SingleSelection, kFollowLeftTop,
      BViewFlag::WillDraw | BViewFlag::Navigable);
  list_view_ = list_view.get();
  auto scroll_view = std::make_unique<BScrollView>(
      "PrefsWindow:scrollView", std::move(list_view), kFollowLeftTop,
      BViewFlag::WillDraw, false, true, BBorderStyle::Fancy);
  const gfx::Rect scroll_frame = scroll_view->Frame();
  back_view_->AddChild(std::move(scroll_view));

  // The page's title and description
  auto desc_view_decor = std::make_unique<BevelView>(
      gfx::Rect{.x0 = scroll_frame.x1 + margin,
                .y0 = margin,
                .x1 = bounds.x1 - margin,
                .y1 = margin + total_height + (float)bt_deep_thickness},
      "PrefsWindow:descViewDecor", bt_deep, kFollowLeftTop,
      BViewFlag::WillDraw);
  const float border = desc_view_decor->edge_thickness();
  const gfx::Rect decor_frame = desc_view_decor->Frame();
  auto desc_text_view = std::make_unique<BTextView>(
      gfx::Rect{.x0 = border,
                .y0 = border,
                .x1 = decor_frame.Width() - border,
                .y1 = decor_frame.Height() - border},
      "PrefsWindow:descTextView",
      gfx::Rect{.x0 = 2,
                .y0 = 2,
                .x1 = decor_frame.Width() - (2 * border) - 4,
                .y1 = 0},
      kFollowLeftTop, BViewFlag::WillDraw);
  desc_text_view_ = desc_text_view.get();
  desc_text_view_->SetViewColor(gfx::Color::FromRgba8(255, 252, 232, 255));
  desc_text_view_->SetStylable(true);
  desc_text_view_->MakeEditable(false);
  desc_text_view_->MakeSelectable(false);
  desc_view_decor->AddChild(std::move(desc_text_view));
  back_view_->AddChild(std::move(desc_view_decor));

  panel_frame_ = gfx::Rect{.x0 = scroll_frame.x1 + margin,
                           .y0 = decor_frame.y1 + margin,
                           .x1 = bounds.x1 - margin,
                           .y1 = scroll_frame.y1 - button_height - margin};

  // The buttons
  const float button_top = bounds.y1 - button_height - margin;
  float left = scroll_frame.x1 + margin;
  auto discard_btn =
      std::make_unique<BButton>(gfx::Rect{.x0 = left,
                                          .y0 = button_top,
                                          .x1 = left + button_width,
                                          .y1 = bounds.y1 - margin},
                                "PrefsWindow:discardBtn", str(s_prefs_discard),
                                std::make_unique<BMessage>(kQuitRequested));
  left += button_width + margin;
  auto save_btn =
      std::make_unique<BButton>(gfx::Rect{.x0 = left,
                                          .y0 = button_top,
                                          .x1 = left + button_width,
                                          .y1 = bounds.y1 - margin},
                                "PrefsWindow:saveBtn", str(s_prefs_save),
                                std::make_unique<BMessage>(msg_save_prefs));
  auto help_btn = std::make_unique<BButton>(
      gfx::Rect{.x0 = bounds.x1 - margin - button_width,
                .y0 = button_top,
                .x1 = bounds.x1 - margin,
                .y1 = bounds.y1 - margin},
      "PrefsWindow:helpBtn", str(s_help),
      std::make_unique<BMessage>(msg_prefs_help));
  back_view_->AddChild(std::move(save_btn));
  back_view_->AddChild(std::move(discard_btn));
  back_view_->AddChild(std::move(help_btn));
}

}  // namespace beezer_app
