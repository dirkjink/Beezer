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

#include <beezer/prefs_view_windows.hpp>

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

PrefsViewWindows::PrefsViewWindows(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_windows), str(s_prefs_desc_windows)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs_Windows", 20, 20));
  render();
}

void PrefsViewWindows::render() {
  float top = margin_;
  auto check_box = [this, &top](const char* name, const char* label) {
    auto box = std::make_unique<BCheckBox>(
        gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
        name, label, nullptr);
    box->ResizeToPreferred();
    top = box->Frame().y1 + v_gap_;
    return add(std::move(box));
  };

  search_chk_ =
      check_box("PrefsViewWindows:searchChk", str(s_prefs_windows_search));
  log_chk_ = check_box("PrefsViewWindows:logChk", str(s_prefs_windows_log));
  comment_chk_ =
      check_box("PrefsViewWindows:commentChk", str(s_prefs_windows_comment));
  ark_info_chk_ =
      check_box("PrefsViewWindows:arkInfoChk", str(s_prefs_windows_arkinfo));
  welcome_chk_ =
      check_box("PrefsViewWindows:welcomeChk", str(s_prefs_windows_welcome));
  prefs_chk_ =
      check_box("PrefsViewWindows:presfChk", str(s_prefs_windows_prefs));
  add_revert_button();
}

void PrefsViewWindows::save() {
  (void)prefs_windows.SetBool(pf_search_wnd, is_checked(search_chk_));
  (void)prefs_windows.SetBool(pf_log_wnd, is_checked(log_chk_));
  (void)prefs_windows.SetBool(pf_comment_wnd, is_checked(comment_chk_));
  (void)prefs_windows.SetBool(pf_ark_info_wnd, is_checked(ark_info_chk_));
  (void)prefs_windows.SetBool(pf_welcome_wnd, is_checked(welcome_chk_));
  (void)prefs_windows.SetBool(pf_prefs_wnd, is_checked(prefs_chk_));
  prefs_windows.write_prefs();
}

void PrefsViewWindows::load() {
  search_chk_->SetValue(
      static_cast<int32>(prefs_windows.find_bool_def(pf_search_wnd, false)));
  log_chk_->SetValue(
      static_cast<int32>(prefs_windows.find_bool_def(pf_log_wnd, true)));
  comment_chk_->SetValue(
      static_cast<int32>(prefs_windows.find_bool_def(pf_comment_wnd, true)));
  ark_info_chk_->SetValue(
      static_cast<int32>(prefs_windows.find_bool_def(pf_ark_info_wnd, true)));
  welcome_chk_->SetValue(
      static_cast<int32>(prefs_windows.find_bool_def(pf_welcome_wnd, true)));
  prefs_chk_->SetValue(
      static_cast<int32>(prefs_windows.find_bool_def(pf_prefs_wnd, true)));
}

}  // namespace beezer_app
