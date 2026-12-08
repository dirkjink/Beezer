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

#include <stdlib.h>

PrefsViewExtract::PrefsViewExtract(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_EXTRACT), str(S_PREFS_DESC_EXTRACT)) {
  SetBitmap(BitmapPool::LoadAppVector("Img:Prefs_Extract", 20, 20));
  Render();
}

void PrefsViewExtract::Render() {
  auto checkBox = [this](float top, const char* name, const char* label) {
    auto box = std::make_unique<BCheckBox>(
        gfx::Rect{m_margin, top, m_margin + 1, top + 1}, name, label, nullptr);
    box->ResizeToPreferred();
    return Add(std::move(box));
  };

  m_openFolderChk = checkBox(m_margin, "PrefsViewExtract:openFolderChk",
                             str(S_PREFS_EXTRACT_OPEN_DIR));
  m_closeChk =
      checkBox(m_openFolderChk->Frame().y1 + m_vGap,
               "PrefsViewExtract:closeChk", str(S_PREFS_EXTRACT_CLOSE_WINDOW));
  BString s = str(S_PREFS_EXTRACT_QUIT_APP);
  s.ReplaceAll("%s", K_APP_TITLE);
  m_quitChk = checkBox(m_closeChk->Frame().y1 + m_vGap,
                       "PrefsViewExtract:quitChk", s.String());
  m_dragChk =
      checkBox(m_quitChk->Frame().y1 + m_vGap, "PrefsViewExtract:dragChk",
               str(S_PREFS_EXTRACT_DRAG_PATH));
  AddRevertButton();
}

void PrefsViewExtract::Save() {
  (void)_prefs_extract.SetBool(kPfOpen, IsChecked(m_openFolderChk));
  (void)_prefs_extract.SetBool(kPfClose, IsChecked(m_closeChk));
  (void)_prefs_extract.SetBool(kPfQuit, IsChecked(m_quitChk));
  (void)_prefs_extract.SetBool(kPfDrag, IsChecked(m_dragChk));
  _prefs_extract.WritePrefs();
}

void PrefsViewExtract::Load() {
  m_openFolderChk->SetValue(_prefs_extract.FindBoolDef(kPfOpen, true));
  m_closeChk->SetValue(_prefs_extract.FindBoolDef(kPfClose, false));
  m_quitChk->SetValue(_prefs_extract.FindBoolDef(kPfQuit, false));
  m_dragChk->SetValue(_prefs_extract.FindBoolDef(kPfDrag, true));
}
