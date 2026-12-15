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

#include <beezer/prefs_view_add.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/prefs_view.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libngui/CheckBox.hpp>
#include <libngui/Control.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

constexpr uint32 msg_warn = 'warn';

PrefsViewAdd::PrefsViewAdd(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_add), str(s_prefs_desc_add)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs_Add", 20, 20));
  render();
}

void PrefsViewAdd::render() {
  auto replace_menu = std::make_unique<BPopUpMenu>("");
  replace_menu_ = replace_menu.get();
  for (const char* label : {str(s_prefs_add_never), str(s_prefs_add_askuser),
                            str(s_prefs_add_always), str(s_prefs_add_bydate)}) {
    replace_menu_->AddItem(std::make_unique<BMenuItem>(label, nullptr));
  }
  replace_field_ = add(std::make_unique<BMenuField>(
      gfx::Rect{.x0 = margin_,
                .y0 = margin_,
                .x1 = Bounds().x1 - margin_,
                .y1 = margin_ + 1},
      "PrefsViewAdd:replaceField", str(s_prefs_add_replace),
      std::move(replace_menu)));
  replace_field_->SetDivider(StringWidth(str(s_prefs_add_replace)) +
                             StringWidth("W"));
  // as high as it needs, as wide as the page (Haiku's version did not shrink it
  // either)
  replace_field_->ResizeToPreferred();
  replace_field_->ResizeTo(Bounds().x1 - (2 * margin_),
                           replace_field_->Frame().Height());

  float top = replace_field_->Frame().y1 + (2 * margin_);
  auto warn_mb_chk = std::make_unique<BCheckBox>(
      gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
      "PrefsViewAdd:warnMBChk", str(s_prefs_add_warnmb),
      std::make_unique<BMessage>(msg_warn));
  warn_mb_chk->ResizeToPreferred();
  warn_mb_chk_ = add(std::move(warn_mb_chk));

  const gfx::Rect warn_frame = warn_mb_chk_->Frame();
  mb_view_ = add(std::make_unique<BTextControl>(
      gfx::Rect{.x0 = warn_frame.x1,
                .y0 = warn_frame.y0 - 2,
                .x1 = warn_frame.x1 + StringWidth("88888") + 8,
                .y1 = warn_frame.y0},
      "PrefsViewAdd:mbView", "", "", nullptr));
  mb_view_->TextView()->DisallowChar(keys::kInsert);
  mb_view_->TextView()->SetMaxBytes(4);
  mb_view_->SetDivider(0);

  auto mb_str_view = std::make_unique<BStringView>(
      gfx::Rect{.x0 = mb_view_->Frame().x1 + 4,
                .y0 = warn_frame.y0 + 1,
                .x1 = mb_view_->Frame().x1 + 5,
                .y1 = warn_frame.y0 + 2},
      "PrefsViewAdd:mbStrView", str(s_prefs_add_mb));
  mb_str_view->ResizeToPreferred();
  add(std::move(mb_str_view));

  top = std::max(warn_frame.y1, mb_view_->Frame().y1) + v_gap_;
  auto drop_chk = std::make_unique<BCheckBox>(
      gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
      "PrefsViewAdd:dropChk", str(s_prefs_confirm_drop), nullptr);
  drop_chk->ResizeToPreferred();
  drop_chk_ = add(std::move(drop_chk));

  top = drop_chk_->Frame().y1 + v_gap_;
  auto sort_chk = std::make_unique<BCheckBox>(
      gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
      "PrefsViewAdd:sortChk", str(s_prefs_add_sort), nullptr);
  sort_chk->ResizeToPreferred();
  sort_chk_ = add(std::move(sort_chk));
  add_revert_button();
}

void PrefsViewAdd::AttachedToWindow() {
  warn_mb_chk_->SetTarget(BMessenger(this));
  PrefsView::AttachedToWindow();
}

void PrefsViewAdd::save() {
  (void)prefs_add().SetInt8(pf_replace_files,
                            (int8)replace_menu_->FindMarkedIndex());
  (void)prefs_add().SetBool(pf_warn_before_add, is_checked(warn_mb_chk_));
  (void)prefs_add().SetInt16(
      pf_warn_amount, (int16)abs(atoi(std::string(mb_view_->Text()).c_str())));
  (void)prefs_add().SetBool(pf_sort_after_add, is_checked(sort_chk_));
  (void)prefs_add().SetBool(pf_confirm_drop_add, is_checked(drop_chk_));
  // NewGUI port: the add settings (Haiku's version wrote the state settings
  // here)
  prefs_add().write_prefs();
}

void PrefsViewAdd::load() {
  if (BMenuItem* item = replace_menu_->ItemAt(
          prefs_add().find_int8_def(pf_replace_files, 1))) {
    item->SetMarked(true);
  }
  const bool warn = prefs_add().find_bool_def(pf_warn_before_add, true);
  warn_mb_chk_->SetValue(static_cast<int32>(warn));
  toggle_mb_view(warn);

  BString buf;
  buf << prefs_add().find_int16_def(pf_warn_amount, 100);
  mb_view_->SetText(buf.String());
  sort_chk_->SetValue(
      static_cast<int32>(prefs_add().find_bool_def(pf_sort_after_add, true)));
  drop_chk_->SetValue(
      static_cast<int32>(prefs_add().find_bool_def(pf_confirm_drop_add, true)));
}

void PrefsViewAdd::MessageReceived(BMessage* message) {
  switch (message->what) {
    case msg_warn: {
      toggle_mb_view(warn_mb_chk_->Value() == kControlOn);
      break;
    }

    default:
      PrefsView::MessageReceived(message);
      break;
  }
}

void PrefsViewAdd::toggle_mb_view(bool enable) { mb_view_->SetEnabled(enable); }

}  // namespace beezer_app
