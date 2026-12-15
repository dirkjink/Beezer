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
#include <libngui/Alert.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Control.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Rect.hpp>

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
  const float right = Bounds().x1;
  auto section = [this](float left, float top, const char* text) {
    auto view = std::make_unique<BStringView>(
        gfx::Rect{.x0 = left, .y0 = top, .x1 = left + 1, .y1 = top + 1}, "",
        text);
    view->SetFont(section_font_);
    view->ResizeToPreferred();
    return add(std::move(view));
  };

  BStringView* default_str_view =
      section(margin_, margin_, str(s_prefs_paths_default));

  float divider = std::max({StringWidth(str(s_prefs_paths_open)),
                            StringWidth(str(s_prefs_paths_add)),
                            StringWidth(str(s_prefs_paths_extract))}) +
                  8;
  BString button_text = str(s_prefs_paths_select);
  button_text << "...";
  float field_right = right - (2 * margin_) - button_width;

  // A text field for a folder with its "Select..." button
  auto make_path_field = [&](float left, float top, const char* name,
                             const char* label, uint32 command,
                             BButton** button) {
    auto control = std::make_unique<BTextControl>(
        gfx::Rect{.x0 = left, .y0 = top, .x1 = field_right, .y1 = top + 1},
        name, label != nullptr ? label : "", "", nullptr);
    if (label != nullptr) {
      control->SetDivider(divider);
      control->SetAlignment(BHorizontalAlignment::Right,
                            BHorizontalAlignment::Left);
    } else {
      control->SetDivider(0);
    }
    control->TextView()->DisallowChar(keys::kInsert);
    BTextControl* added = add(std::move(control));
    const gfx::Rect frame = added->Frame();
    *button = add(std::make_unique<BButton>(
        gfx::Rect{.x0 = frame.x1 + margin_,
                  .y0 = frame.y0 - 4,
                  .x1 = frame.x1 + margin_ + button_width,
                  .y1 = frame.y0 - 4 + button_height},
        std::string(name) + "Btn", button_text.String(),
        std::make_unique<BMessage>(command)));
    return added;
  };

  open_path_view_ =
      make_path_field(3 * margin_, default_str_view->Frame().y1 + v_gap_ + 6,
                      "PrefsViewPaths:openPathView", str(s_prefs_paths_open),
                      msg_select_open_path, &open_path_btn_);
  add_path_view_ =
      make_path_field(3 * margin_, open_path_view_->Frame().y1 + v_gap_ + 6,
                      "PrefsViewPaths:addPathView", str(s_prefs_paths_add),
                      msg_select_add_path, &add_path_btn_);

  // Where to extract: beside the archive or in a folder
  float top = add_path_view_->Frame().y1 + (2 * v_gap_) + 10;
  auto extract_str_view = std::make_unique<BStringView>(
      gfx::Rect{
          .x0 = 3 * margin_, .y0 = top, .x1 = (3 * margin_) + 1, .y1 = top + 1},
      "PrefsViewPaths:extractStrView", str(s_prefs_paths_extract));
  extract_str_view->ResizeToPreferred();
  BStringView* extract_str = add(std::move(extract_str_view));

  top = extract_str->Frame().y1 + v_gap_;
  const float left = extract_str->Frame().x0 + (3 * margin_);
  auto ark_dir_opt = std::make_unique<BRadioButton>(
      gfx::Rect{.x0 = left, .y0 = top, .x1 = left + 1, .y1 = top + 1},
      "PrefsViewPaths:arkDirOpt", str(s_prefs_paths_arkdir),
      std::make_unique<BMessage>(msg_ark_dir));
  ark_dir_opt->ResizeToPreferred();
  ark_dir_opt_ = add(std::move(ark_dir_opt));
  top = ark_dir_opt_->Frame().y1 + v_gap_ + 1;
  auto use_dir_opt = std::make_unique<BRadioButton>(
      gfx::Rect{.x0 = left, .y0 = top, .x1 = left + 1, .y1 = top + 1},
      "PrefsViewPaths:useDirOpt", str(s_prefs_paths_usedir),
      std::make_unique<BMessage>(msg_use_dir));
  use_dir_opt->ResizeToPreferred();
  use_dir_opt_ = add(std::move(use_dir_opt));
  use_dir_opt_->SetValue(kControlOn);

  const float extract_left =
      std::max(use_dir_opt_->Frame().x1 + 4, (3 * margin_) + divider);
  extract_path_view_ = make_path_field(
      extract_left, use_dir_opt_->Frame().y0, "PrefsViewPaths:extractPathView",
      nullptr, msg_select_extract_path, &extract_path_btn_);

  // The favorite paths
  BStringView* fav_str_view = section(
      default_str_view->Frame().x0,
      std::max(extract_path_view_->Frame().y1, use_dir_opt_->Frame().y1) +
          margin_ + v_gap_ + 8,
      str(s_prefs_paths_favorite));

  auto gen_chk = std::make_unique<BCheckBox>(
      gfx::Rect{.x0 = 3 * margin_, .y0 = 0, .x1 = (3 * margin_) + 1, .y1 = 1},
      "PrefsViewPaths:genChk", str(s_prefs_paths_generate), nullptr);
  gen_chk->ResizeToPreferred();
  const float gen_height = gen_chk->Frame().Height();

  const float scroll_bar = 14;
  const float list_top = fav_str_view->Frame().y1 + v_gap_ + margin_;
  const float list_bottom = Bounds().y1 - margin_ - scroll_bar - gen_height - 6;
  auto fav_list_view = std::make_unique<BListView>(
      gfx::Rect{.x0 = 5 * margin_,
                .y0 = list_top,
                .x1 = field_right - scroll_bar - margin_,
                .y1 = std::max(list_bottom, list_top + 20)},
      "PrefsViewPaths:favListView", BListViewType::SingleSelection,
      kFollowLeftTop,
      BViewFlag::WillDraw | BViewFlag::Navigable | BViewFlag::FrameEvents);
  fav_list_view_ = fav_list_view.get();
  auto scroll_view = std::make_unique<BScrollView>(
      "PrefsViewPaths:scrollView", std::move(fav_list_view), kFollowLeftTop,
      BViewFlag::WillDraw | BViewFlag::FrameEvents, true, true,
      BBorderStyle::Fancy);
  const gfx::Rect scroll_frame = scroll_view->Frame();
  add(std::move(scroll_view));

  gen_chk->MoveTo(
      {.x = gen_chk->Frame().x0, .y = scroll_frame.y1 + v_gap_ + 4});
  gen_chk_ = add(std::move(gen_chk));

  // Adding and removing favorites
  auto add_btn = std::make_unique<ImageButton>(
      gfx::Rect{.x0 = scroll_frame.x1 + margin_,
                .y0 = scroll_frame.y0 + 1,
                .x1 = scroll_frame.x1 + margin_ + 21,
                .y1 = scroll_frame.y0 + 22},
      "PrefsViewPaths:addBnt", nullptr,
      BitmapPool::load_app_vector("Img:PlusSign", 20, 20), nullptr,
      std::make_unique<BMessage>(msg_add_clicked), false,
      ViewColor().value_or(background_color), below_icon, true, true, true);
  add_btn_ = add(std::move(add_btn));
  const gfx::Rect add_frame = add_btn_->Frame();
  auto remove_btn = std::make_unique<ImageButton>(
      gfx::Rect{.x0 = add_frame.x0,
                .y0 = add_frame.y1 + (2 * margin_) - 3,
                .x1 = add_frame.x1,
                .y1 = add_frame.y1 + (2 * margin_) - 3 + 21},
      "PrefsViewPaths:removeBtn", nullptr,
      BitmapPool::load_app_vector("Img:MinusSign", 20, 20), nullptr,
      std::make_unique<BMessage>(msg_remove_clicked), false,
      ViewColor().value_or(background_color), below_icon, true, true, true);
  remove_btn_ = add(std::move(remove_btn));
  add_revert_button();
}

void PrefsViewPaths::save() {
  (void)prefs_paths().SetString(pf_def_open_path, open_path_view_->Text());
  (void)prefs_paths().SetString(pf_def_add_path, add_path_view_->Text());
  (void)prefs_paths().SetString(pf_def_extract_path,
                                extract_path_view_->Text());
  (void)prefs_paths().SetBool(pf_use_ark_dir,
                              ark_dir_opt_->Value() == kControlOn);

  BMessage fav_path_msg('fav!');
  for (int32 i = 0; i < fav_list_view_->CountItems(); i++) {
    (void)fav_path_msg.AddString(
        path_field,
        dynamic_cast<BStringItem*>(fav_list_view_->ItemAt(i))->Text());
  }
  (void)prefs_paths().RemoveName(pf_fav_paths_msg);
  (void)prefs_paths().AddMessage(pf_fav_paths_msg, fav_path_msg);
  (void)prefs_paths().SetBool(pf_gen_path, is_checked(gen_chk_));
  prefs_paths().write_prefs();
}

void PrefsViewPaths::load() {
  open_path_view_->SetText(prefs_paths().GetString(pf_def_open_path, ""));
  add_path_view_->SetText(prefs_paths().GetString(pf_def_add_path, ""));
  extract_path_view_->SetText(prefs_paths().GetString(pf_def_extract_path, ""));

  if (prefs_paths().HasBool(pf_use_ark_dir)) {
    const bool use_ark_dir = prefs_paths().GetBool(pf_use_ark_dir, false);
    if (use_ark_dir) {
      ark_dir_opt_->SetValue(kControlOn);
    } else {
      use_dir_opt_->SetValue(kControlOn);
    }
    toggle_extract_path_view(!use_ark_dir);
  }

  if (auto fav_path_msg = prefs_paths().FindMessage(pf_fav_paths_msg)) {
    fav_list_view_->MakeEmpty();
    for (int32 i = 0; auto path = fav_path_msg->FindString(path_field, i);
         i++) {
      fav_list_view_->AddItem(std::make_unique<BStringItem>(*path));
    }
  }

  gen_chk_->SetValue(
      static_cast<int32>(prefs_paths().find_bool_def(pf_gen_path, true)));
}

void PrefsViewPaths::AttachedToWindow() {
  const BMessenger self(this);
  open_path_btn_->SetTarget(self);
  add_path_btn_->SetTarget(self);
  extract_path_btn_->SetTarget(self);
  ark_dir_opt_->SetTarget(self);
  use_dir_opt_->SetTarget(self);
  add_btn_->set_target(this);
  remove_btn_->set_target(this);
  PrefsView::AttachedToWindow();
}

void PrefsViewPaths::MessageReceived(BMessage* message) {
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
      PrefsView::MessageReceived(message);
      break;
  }
}

void PrefsViewPaths::on_select_open_path(BMessage* message) {
  // NewGUI port: the system's folder dialog
  if (open_panel_ == nullptr) {
    open_panel_ = std::make_unique<BFilePanel>(
        BFilePanelMode::Open, BMessenger(this), std::string_view(),
        BNodeFlavor::Directory, false);
    open_panel_->SetButtonLabel(BFilePanelButton::Default,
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

  auto panel_message = std::make_unique<BMessage>(msg_path_selected);
  (void)panel_message->AddInt32(path_target, (int32)message->what);
  open_panel_->SetMessage(std::move(panel_message));
  open_panel_->SetTitle(title);
  (void)open_panel_->Show();
}

void PrefsViewPaths::on_path_selected(BMessage* message) {
  const std::string path(message->GetString("paths", ""));
  if (path.empty()) {
    return;
  }

  switch ((uint32)message->GetInt32(path_target, 0)) {
    case msg_select_open_path:
      open_path_view_->SetText(path);
      break;
    case msg_select_add_path:
      add_path_view_->SetText(path);
      break;
    case msg_select_extract_path:
      extract_path_view_->SetText(path);
      break;
    case msg_add_clicked: {
      // check if the path is already not there in the list, only then add
      // it
      for (int32 i = 0; i < fav_list_view_->CountItems(); i++) {
        if (dynamic_cast<BStringItem*>(fav_list_view_->ItemAt(i))->Text() ==
            path) {
          BString err_string = str(s_prefs_paths_not_unique);
          err_string.ReplaceAll("%s", path.c_str());
          auto err_alert =
              std::make_unique<BAlert>("error", err_string.String(), str(s_ok));
          err_alert->SetShortcut(0L, keys::kEscape);
          (void)BAlert::Go(std::move(err_alert));
          return;
        }
      }

      const int32 sel_index = fav_list_view_->CurrentSelection(0L);
      if (sel_index >= 0) {
        fav_list_view_->AddItem(std::make_unique<BStringItem>(path), sel_index);
      } else {
        fav_list_view_->AddItem(std::make_unique<BStringItem>(path));
      }
      break;
    }
    default:
      break;
  }
}

void PrefsViewPaths::on_remove_clicked() {
  const int32 sel_index = fav_list_view_->CurrentSelection(0L);
  if (sel_index >= 0L) {
    (void)fav_list_view_->RemoveItem(sel_index);
    if (fav_list_view_->CountItems() - 1 >= sel_index) {
      fav_list_view_->Select(sel_index, false);
    } else if (fav_list_view_->CountItems() > 0) {
      fav_list_view_->Select(fav_list_view_->CountItems() - 1, false);
    }
  }
}

void PrefsViewPaths::toggle_extract_path_view(bool enable) {
  extract_path_view_->SetEnabled(enable);
  extract_path_btn_->SetEnabled(enable);
}

}  // namespace beezer_app
