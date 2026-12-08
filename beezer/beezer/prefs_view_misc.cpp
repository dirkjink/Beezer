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

#include <stdlib.h>

PrefsViewMisc::PrefsViewMisc(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_MISC), str(S_PREFS_DESC_MISC)) {
  SetBitmap(BitmapPool::LoadAppVector("Img:Prefs", 20, 20));
  Render();
}

void PrefsViewMisc::Render() {
  BString startupLabel = str(S_PREFS_MISC_STARTUP);
  startupLabel.ReplaceAll("%s", K_APP_TITLE);
  float maxWidth = std::max(StringWidth(str(S_PREFS_MISC_ALLCLOSE)),
                            StringWidth(startupLabel.String())) +
                   5;
  float right = Bounds().x1 - m_margin;
  auto menuField = [this, right](float top, const char* name, const char* label,
                                 std::unique_ptr<BPopUpMenu> menu,
                                 float divider) {
    auto field = std::make_unique<BMenuField>(
        gfx::Rect{m_margin, top, right, top + 1}, name, label, std::move(menu));
    field->SetDivider(divider);
    // as high as it needs, as wide as the page (Haiku's version did not shrink
    // it either)
    field->ResizeToPreferred();
    field->ResizeTo(right - m_margin, field->Frame().Height());
    return Add(std::move(field));
  };

  // The startup fields
  auto startupPopUp = std::make_unique<BPopUpMenu>("");
  m_startupPopUp = startupPopUp.get();
  for (const char* label : {str(S_PREFS_MISC_WELCOME), str(S_PREFS_MISC_CREATE),
                            str(S_PREFS_MISC_OPEN)}) {
    m_startupPopUp->AddItem(std::make_unique<BMenuItem>(label, nullptr));
  }
  m_startupField =
      menuField(m_margin, "PrefsViewMisc:startupField", startupLabel.String(),
                std::move(startupPopUp), maxWidth);
  m_startupField->SetAlignment(BHorizontalAlignment::Right);

  // The quit fields
  auto quitPopUp = std::make_unique<BPopUpMenu>("");
  m_quitPopUp = quitPopUp.get();
  m_quitPopUp->AddItem(
      std::make_unique<BMenuItem>(str(S_PREFS_MISC_WELCOME), nullptr));
  BString buf = str(S_PREFS_MISC_QUIT);
  buf.ReplaceAll("%s", K_APP_TITLE);
  m_quitPopUp->AddItem(std::make_unique<BMenuItem>(buf.String(), nullptr));
  m_quitField = menuField(m_startupField->Frame().y1 + m_vGap + 2,
                          "PrefsViewMisc:quitField", str(S_PREFS_MISC_ALLCLOSE),
                          std::move(quitPopUp), maxWidth);
  m_quitField->SetAlignment(BHorizontalAlignment::Right);

  // Other controls
  float top = m_quitField->Frame().y1 + 2 * m_margin;
  auto commentChk = std::make_unique<BCheckBox>(
      gfx::Rect{m_margin, top, m_margin + 1, top + 1},
      "PrefsViewMisc:commentChk", str(S_PREFS_MISC_COMMENTS), nullptr);
  commentChk->ResizeToPreferred();
  m_commentChk = Add(std::move(commentChk));

  // NewGUI port: no registering of the file types here (Haiku's MIME database)
  auto arkTypePopUp = std::make_unique<BPopUpMenu>("");
  m_arkTypePopUp = arkTypePopUp.get();
  for (const auto& [type, extension] : ArchiveTypesAndExtensions()) {
    m_arkTypePopUp->AddItem(std::make_unique<BMenuItem>(type, nullptr));
  }
  m_arkTypeField = menuField(m_commentChk->Frame().y1 + 2 * m_margin,
                             "PrefsViewMisc:arkTypeField",
                             str(S_PREFS_MISC_DEFARK), std::move(arkTypePopUp),
                             StringWidth(str(S_PREFS_MISC_DEFARK)) + 5);
  AddRevertButton();
}

void PrefsViewMisc::Save() {
  (void)_prefs_misc.SetBool(kPfWelcomeOnQuit,
                            m_quitPopUp->ItemAt(0)->IsMarked());
  (void)_prefs_misc.SetInt8(kPfStartup,
                            (int8)m_startupPopUp->FindMarkedIndex());
  (void)_prefs_misc.SetBool(kPfShowCommentOnOpen, IsChecked(m_commentChk));
  if (BMenuItem* item = m_arkTypePopUp->FindMarked()) {
    (void)_prefs_misc.SetString(kPfDefaultArk, item->Label());
  }
  _prefs_misc.WritePrefs();
}

void PrefsViewMisc::Load() {
  m_quitPopUp->ItemAt(_prefs_misc.FindBoolDef(kPfWelcomeOnQuit, true) ? 0 : 1)
      ->SetMarked(true);
  if (BMenuItem* item =
          m_startupPopUp->ItemAt(_prefs_misc.FindInt8Def(kPfStartup, 0))) {
    item->SetMarked(true);
  }
  m_commentChk->SetValue(_prefs_misc.FindBoolDef(kPfShowCommentOnOpen, true));

  BMenuItem* item = NULL;
  if (_prefs_misc.HasString(kPfDefaultArk)) {
    item = m_arkTypePopUp->FindItem(
        std::string(_prefs_misc.GetString(kPfDefaultArk, "")));
  }
  if (item == NULL && m_arkTypePopUp->CountItems() > 0) {
    item = m_arkTypePopUp->ItemAt(m_arkTypePopUp->CountItems() - 1);
  }
  if (item) {
    item->SetMarked(true);
  }
}
