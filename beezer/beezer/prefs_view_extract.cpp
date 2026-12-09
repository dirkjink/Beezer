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

#include <beezer/prefs_view_extract.hpp>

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

PrefsViewExtract::PrefsViewExtract(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_extract), str(s_prefs_desc_extract)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs_Extract", 20, 20));
  render();
}

void PrefsViewExtract::render() {
  auto check_box = [this](float top, const char* name, const char* label) {
    auto box = std::make_unique<BCheckBox>(
        gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
        name, label, nullptr);
    box->ResizeToPreferred();
    return add(std::move(box));
  };

  open_folder_chk_ = check_box(margin_, "PrefsViewExtract:openFolderChk",
                               str(s_prefs_extract_open_dir));
  close_chk_ =
      check_box(open_folder_chk_->Frame().y1 + v_gap_,
                "PrefsViewExtract:closeChk", str(s_prefs_extract_close_window));
  BString s = str(s_prefs_extract_quit_app);
  s.ReplaceAll("%s", K_APP_TITLE);
  quit_chk_ = check_box(close_chk_->Frame().y1 + v_gap_,
                        "PrefsViewExtract:quitChk", s.String());
  drag_chk_ =
      check_box(quit_chk_->Frame().y1 + v_gap_, "PrefsViewExtract:dragChk",
                str(s_prefs_extract_drag_path));
  add_revert_button();
}

void PrefsViewExtract::save() {
  (void)prefs_extract.SetBool(pf_open, is_checked(open_folder_chk_));
  (void)prefs_extract.SetBool(pf_close, is_checked(close_chk_));
  (void)prefs_extract.SetBool(pf_quit, is_checked(quit_chk_));
  (void)prefs_extract.SetBool(pf_drag, is_checked(drag_chk_));
  prefs_extract.write_prefs();
}

void PrefsViewExtract::load() {
  open_folder_chk_->SetValue(
      static_cast<int32>(prefs_extract.find_bool_def(pf_open, true)));
  close_chk_->SetValue(
      static_cast<int32>(prefs_extract.find_bool_def(pf_close, false)));
  quit_chk_->SetValue(
      static_cast<int32>(prefs_extract.find_bool_def(pf_quit, false)));
  drag_chk_->SetValue(
      static_cast<int32>(prefs_extract.find_bool_def(pf_drag, true)));
}

}  // namespace beezer_app
