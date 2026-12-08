/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <libngui/CheckBox.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <stdlib.h>

#include <beezer/AppConstants.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/UIConstants.hpp>
#include <beezer/PrefsViewWindows.hpp>



PrefsViewWindows::PrefsViewWindows(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_WINDOWS), str(S_PREFS_DESC_WINDOWS))
{
    SetBitmap(BitmapPool::LoadAppVector("Img:Prefs_Windows", 20, 20));
    Render();
}



void PrefsViewWindows::Render()
{
    float top = m_margin;
    auto checkBox = [this, &top](const char* name, const char* label)
    {
        auto box = std::make_unique<BCheckBox>(gfx::Rect{m_margin, top, m_margin + 1, top + 1}, name, label, nullptr);
        box->ResizeToPreferred();
        top = box->Frame().y1 + m_vGap;
        return Add(std::move(box));
    };

    m_searchChk = checkBox("PrefsViewWindows:searchChk", str(S_PREFS_WINDOWS_SEARCH));
    m_logChk = checkBox("PrefsViewWindows:logChk", str(S_PREFS_WINDOWS_LOG));
    m_commentChk = checkBox("PrefsViewWindows:commentChk", str(S_PREFS_WINDOWS_COMMENT));
    m_arkInfoChk = checkBox("PrefsViewWindows:arkInfoChk", str(S_PREFS_WINDOWS_ARKINFO));
    m_welcomeChk = checkBox("PrefsViewWindows:welcomeChk", str(S_PREFS_WINDOWS_WELCOME));
    m_prefsChk = checkBox("PrefsViewWindows:presfChk", str(S_PREFS_WINDOWS_PREFS));
    AddRevertButton();
}



void PrefsViewWindows::Save()
{
    (void)_prefs_windows.SetBool(kPfSearchWnd, IsChecked(m_searchChk));
    (void)_prefs_windows.SetBool(kPfLogWnd, IsChecked(m_logChk));
    (void)_prefs_windows.SetBool(kPfCommentWnd, IsChecked(m_commentChk));
    (void)_prefs_windows.SetBool(kPfArkInfoWnd, IsChecked(m_arkInfoChk));
    (void)_prefs_windows.SetBool(kPfWelcomeWnd, IsChecked(m_welcomeChk));
    (void)_prefs_windows.SetBool(kPfPrefsWnd, IsChecked(m_prefsChk));
    _prefs_windows.WritePrefs();
}



void PrefsViewWindows::Load()
{
    m_searchChk->SetValue(_prefs_windows.FindBoolDef(kPfSearchWnd, false));
    m_logChk->SetValue(_prefs_windows.FindBoolDef(kPfLogWnd, true));
    m_commentChk->SetValue(_prefs_windows.FindBoolDef(kPfCommentWnd, true));
    m_arkInfoChk->SetValue(_prefs_windows.FindBoolDef(kPfArkInfoWnd, true));
    m_welcomeChk->SetValue(_prefs_windows.FindBoolDef(kPfWelcomeWnd, true));
    m_prefsChk->SetValue(_prefs_windows.FindBoolDef(kPfPrefsWnd, true));
}
