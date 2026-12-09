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

#include <beezer/prefs_view_misc.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/archiver_mgr.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/prefs_view.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libngui/CheckBox.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

PrefsViewMisc::PrefsViewMisc(gfx::Rect frame)
    : PrefsView(frame, str(s_prefs_title_misc), str(s_prefs_desc_misc)) {
  set_bitmap(BitmapPool::load_app_vector("Img:Prefs", 20, 20));
  render();
}

void PrefsViewMisc::render() {
  BString startup_label = str(s_prefs_misc_startup);
  startup_label.ReplaceAll("%s", app_title);
  const float max_width = std::max(StringWidth(str(s_prefs_misc_allclose)),
                                   StringWidth(startup_label.String())) +
                          5;
  const float right = Bounds().x1 - margin_;
  auto menu_field = [this, right](
                        float top, const char* name, const char* label,
                        std::unique_ptr<BPopUpMenu> menu, float divider) {
    auto field = std::make_unique<BMenuField>(
        gfx::Rect{.x0 = margin_, .y0 = top, .x1 = right, .y1 = top + 1}, name,
        label, std::move(menu));
    field->SetDivider(divider);
    // as high as it needs, as wide as the page (Haiku's version did not shrink
    // it either)
    field->ResizeToPreferred();
    field->ResizeTo(right - margin_, field->Frame().Height());
    return add(std::move(field));
  };

  // The startup fields
  auto startup_pop_up = std::make_unique<BPopUpMenu>("");
  startup_pop_up_ = startup_pop_up.get();
  for (const char* label : {str(s_prefs_misc_welcome), str(s_prefs_misc_create),
                            str(s_prefs_misc_open)}) {
    startup_pop_up_->AddItem(std::make_unique<BMenuItem>(label, nullptr));
  }
  startup_field_ =
      menu_field(margin_, "PrefsViewMisc:startupField", startup_label.String(),
                 std::move(startup_pop_up), max_width);
  startup_field_->SetAlignment(BHorizontalAlignment::Right);

  // The quit fields
  auto quit_pop_up = std::make_unique<BPopUpMenu>("");
  quit_pop_up_ = quit_pop_up.get();
  quit_pop_up_->AddItem(
      std::make_unique<BMenuItem>(str(s_prefs_misc_welcome), nullptr));
  BString buf = str(s_prefs_misc_quit);
  buf.ReplaceAll("%s", app_title);
  quit_pop_up_->AddItem(std::make_unique<BMenuItem>(buf.String(), nullptr));
  quit_field_ = menu_field(
      startup_field_->Frame().y1 + v_gap_ + 2, "PrefsViewMisc:quitField",
      str(s_prefs_misc_allclose), std::move(quit_pop_up), max_width);
  quit_field_->SetAlignment(BHorizontalAlignment::Right);

  // Other controls
  const float top = quit_field_->Frame().y1 + (2 * margin_);
  auto comment_chk = std::make_unique<BCheckBox>(
      gfx::Rect{.x0 = margin_, .y0 = top, .x1 = margin_ + 1, .y1 = top + 1},
      "PrefsViewMisc:commentChk", str(s_prefs_misc_comments), nullptr);
  comment_chk->ResizeToPreferred();
  comment_chk_ = add(std::move(comment_chk));

  // NewGUI port: no registering of the file types here (Haiku's MIME database)
  auto ark_type_pop_up = std::make_unique<BPopUpMenu>("");
  ark_type_pop_up_ = ark_type_pop_up.get();
  for (const auto& [type, extension] : archive_types_and_extensions()) {
    ark_type_pop_up_->AddItem(std::make_unique<BMenuItem>(type, nullptr));
  }
  ark_type_field_ = menu_field(
      comment_chk_->Frame().y1 + (2 * margin_), "PrefsViewMisc:arkTypeField",
      str(s_prefs_misc_defark), std::move(ark_type_pop_up),
      StringWidth(str(s_prefs_misc_defark)) + 5);
  add_revert_button();
}

void PrefsViewMisc::save() {
  (void)prefs_misc().SetBool(pf_welcome_on_quit,
                             quit_pop_up_->ItemAt(0)->IsMarked());
  (void)prefs_misc().SetInt8(pf_startup,
                             (int8)startup_pop_up_->FindMarkedIndex());
  (void)prefs_misc().SetBool(pf_show_comment_on_open, is_checked(comment_chk_));
  if (BMenuItem* item = ark_type_pop_up_->FindMarked()) {
    (void)prefs_misc().SetString(pf_default_ark, item->Label());
  }
  prefs_misc().write_prefs();
}

void PrefsViewMisc::load() {
  quit_pop_up_
      ->ItemAt(prefs_misc().find_bool_def(pf_welcome_on_quit, true) ? 0 : 1)
      ->SetMarked(true);
  if (BMenuItem* item =
          startup_pop_up_->ItemAt(prefs_misc().find_int8_def(pf_startup, 0))) {
    item->SetMarked(true);
  }
  comment_chk_->SetValue(static_cast<int32>(
      prefs_misc().find_bool_def(pf_show_comment_on_open, true)));

  BMenuItem* item = nullptr;
  if (prefs_misc().HasString(pf_default_ark)) {
    item = ark_type_pop_up_->FindItem(
        std::string(prefs_misc().GetString(pf_default_ark, "")));
  }
  if (item == nullptr && ark_type_pop_up_->CountItems() > 0) {
    item = ark_type_pop_up_->ItemAt(ark_type_pop_up_->CountItems() - 1);
  }
  if (item != nullptr) {
    item->SetMarked(true);
  }
}

}  // namespace beezer_app
