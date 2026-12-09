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

#include <beezer/prefs_view_recent.hpp>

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

#include <algorithm>
#include <string>

#include <cstdlib>

namespace beezer_app {

PrefsViewRecent::PrefsViewRecent(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_recent), str(s_prefs_desc_recent)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs_Recent", 20, 20));
  render();
}

void PrefsViewRecent::render() {
  auto section = [this](float top, const char* text) {
    auto view = std::make_unique<BStringView>(
        gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
        "", text);
    view->SetFont(section_font_);
    view->ResizeToPreferred();
    return add(std::move(view));
  };
  auto number = [this](float top, const char* name, const char* label) {
    float str_w = StringWidth(label) + 6;
    auto control = std::make_unique<BTextControl>(
        gfx::Rect{.x0 = 3 * margin_,
                  .y0 = top,
                  .x1 = (3 * margin_) + str_w + StringWidth("WWW") + 8,
                  .y1 = top + 1},
        name, label, "", nullptr);
    control->TextView()->SetMaxBytes(2);
    control->TextView()->DisallowChar(keys::kInsert);
    control->SetDivider(str_w);
    return add(std::move(control));
  };

  BStringView* ark_str_view = section(margin_, str(s_prefs_recent_archives));
  recent_ark_view_ =
      number(ark_str_view->Frame().y1 + v_gap_ + 2,
             "PrefsViewRecent:recentArkView", str(s_prefs_recent_numark));
  float top = recent_ark_view_->Frame().y1 + v_gap_ + 2;
  auto show_path_chk = std::make_unique<BCheckBox>(
      gfx::Rect{
          .x0 = 3 * margin_, .y0 = top, .x1 = (3 * margin_) + 1, .y1 = top + 1},
      "PrefsViewRecent:showPathChk", str(s_prefs_recent_showpath), nullptr);
  show_path_chk->ResizeToPreferred();
  show_path_chk_ = add(std::move(show_path_chk));
  BStringView* ext_str_view = section(show_path_chk_->Frame().y1 + v_gap_ + 8,
                                      str(s_prefs_recent_extracts));
  recent_ext_view_ =
      number(ext_str_view->Frame().y1 + v_gap_ + 2,
             "PrefsViewRecent:recentExtView", str(s_prefs_recent_numext));
  add_revert_button();
}

void PrefsViewRecent::save() {
  (void)prefs_recent.SetBool(pf_show_path_in_recent,
                             is_checked(show_path_chk_));
  (void)prefs_recent.SetInt8(
      pf_num_recent_ark,
      (int8)abs(atoi(std::string(recent_ark_view_->Text()).c_str())));
  (void)prefs_recent.SetInt8(
      pf_num_recent_ext,
      (int8)abs(atoi(std::string(recent_ext_view_->Text()).c_str())));
  // NewGUI port: the recent settings (Haiku's version wrote the state settings
  // here)
  prefs_recent.write_prefs();
}

void PrefsViewRecent::load() {
  show_path_chk_->SetValue(static_cast<int32>(
      prefs_recent.find_bool_def(pf_show_path_in_recent, false)));
  BString buf;
  buf << prefs_recent.find_int8_def(pf_num_recent_ark, 10);
  recent_ark_view_->SetText(buf.String());
  buf = "";
  buf << prefs_recent.find_int8_def(pf_num_recent_ext, 5);
  recent_ext_view_->SetText(buf.String());
}

}  // namespace beezer_app
