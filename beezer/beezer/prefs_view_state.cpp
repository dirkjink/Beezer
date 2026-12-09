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

#include <beezer/prefs_view_state.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/ui_constants.hpp>

#include <libngui/CheckBox.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <cstdlib>

namespace beezer_app {

PrefsViewState::PrefsViewState(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_state), str(s_prefs_desc_state)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs_State", 20, 20));
  render();
}

void PrefsViewState::render() {
  auto section = [this](float top, const char* text) {
    auto view = std::make_unique<BStringView>(
        gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
        "", text);
    view->SetFont(section_font_);
    view->ResizeToPreferred();
    return add(std::move(view));
  };
  auto check_box = [this](float top, const char* name, const char* label) {
    auto box = std::make_unique<BCheckBox>(gfx::Rect{.x0 = 3 * margin_,
                                                     .y0 = top,
                                                     .x1 = (3 * margin_) + 1,
                                                     .y1 = top + 1},
                                           name, label, nullptr);
    box->ResizeToPreferred();
    return add(std::move(box));
  };

  BStringView* store_str_view = section(margin_, str(s_prefs_state_store));
  store_ui_chk_ = check_box(store_str_view->Frame().y1 + v_gap_,
                            "PrefsViewState:storeUIChk", str(s_prefs_state_ui));
  store_ark_chk_ =
      check_box(store_ui_chk_->Frame().y1 + v_gap_,
                "PrefsViewState:storeArkChk", str(s_prefs_state_ark));
  BStringView* restore_str_view =
      section(store_ark_chk_->Frame().y1 + v_gap_ +
                  (store_ark_chk_->Frame().Height() / 2),
              str(s_prefs_state_restore));
  restore_ui_chk_ =
      check_box(restore_str_view->Frame().y1 + v_gap_,
                "PrefsViewState:restoreUIChk", str(s_prefs_state_ui));
  restore_ark_chk_ =
      check_box(restore_ui_chk_->Frame().y1 + v_gap_,
                "PrefsViewState:restoreArkChk", str(s_prefs_state_ark));
  add_revert_button();
}

void PrefsViewState::save() {
  (void)prefs_state.SetBool(pf_store_ui, is_checked(store_ui_chk_));
  (void)prefs_state.SetBool(pf_restore_ui, is_checked(restore_ui_chk_));
  (void)prefs_state.SetBool(pf_store_ark, is_checked(store_ark_chk_));
  (void)prefs_state.SetBool(pf_restore_ark, is_checked(restore_ark_chk_));
  prefs_state.write_prefs();
}

void PrefsViewState::load() {
  store_ui_chk_->SetValue(
      static_cast<int32>(prefs_state.find_bool_def(pf_store_ui, false)));
  restore_ui_chk_->SetValue(
      static_cast<int32>(prefs_state.find_bool_def(pf_restore_ui, true)));
  store_ark_chk_->SetValue(
      static_cast<int32>(prefs_state.find_bool_def(pf_store_ark, false)));
  restore_ark_chk_->SetValue(
      static_cast<int32>(prefs_state.find_bool_def(pf_restore_ark, true)));
}

}  // namespace beezer_app
