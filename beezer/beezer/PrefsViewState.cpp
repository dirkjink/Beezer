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
#include <beezer/PrefsViewState.hpp>



PrefsViewState::PrefsViewState(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_STATE), str(S_PREFS_DESC_STATE))
{
    SetBitmap(BitmapPool::LoadAppVector("Img:Prefs_State", 20, 20));
    Render();
}



void PrefsViewState::Render()
{
    auto section = [this](float top, const char* text)
    {
        auto view = std::make_unique<BStringView>(gfx::Rect{m_margin, top, m_margin + 1, top + 1}, "", text);
        view->SetFont(m_sectionFont);
        view->ResizeToPreferred();
        return Add(std::move(view));
    };
    auto checkBox = [this](float top, const char* name, const char* label)
    {
        auto box = std::make_unique<BCheckBox>(gfx::Rect{3 * m_margin, top, 3 * m_margin + 1, top + 1}, name, label,
                                               nullptr);
        box->ResizeToPreferred();
        return Add(std::move(box));
    };

    BStringView* storeStrView = section(m_margin, str(S_PREFS_STATE_STORE));
    m_storeUIChk = checkBox(storeStrView->Frame().y1 + m_vGap, "PrefsViewState:storeUIChk", str(S_PREFS_STATE_UI));
    m_storeArkChk = checkBox(m_storeUIChk->Frame().y1 + m_vGap, "PrefsViewState:storeArkChk",
                             str(S_PREFS_STATE_ARK));
    BStringView* restoreStrView = section(m_storeArkChk->Frame().y1 + m_vGap + m_storeArkChk->Frame().Height() / 2,
                                          str(S_PREFS_STATE_RESTORE));
    m_restoreUIChk = checkBox(restoreStrView->Frame().y1 + m_vGap, "PrefsViewState:restoreUIChk",
                              str(S_PREFS_STATE_UI));
    m_restoreArkChk = checkBox(m_restoreUIChk->Frame().y1 + m_vGap, "PrefsViewState:restoreArkChk",
                               str(S_PREFS_STATE_ARK));
    AddRevertButton();
}



void PrefsViewState::Save()
{
    (void)_prefs_state.SetBool(kPfStoreUI, IsChecked(m_storeUIChk));
    (void)_prefs_state.SetBool(kPfRestoreUI, IsChecked(m_restoreUIChk));
    (void)_prefs_state.SetBool(kPfStoreArk, IsChecked(m_storeArkChk));
    (void)_prefs_state.SetBool(kPfRestoreArk, IsChecked(m_restoreArkChk));
    _prefs_state.WritePrefs();
}



void PrefsViewState::Load()
{
    m_storeUIChk->SetValue(_prefs_state.FindBoolDef(kPfStoreUI, false));
    m_restoreUIChk->SetValue(_prefs_state.FindBoolDef(kPfRestoreUI, true));
    m_storeArkChk->SetValue(_prefs_state.FindBoolDef(kPfStoreArk, false));
    m_restoreArkChk->SetValue(_prefs_state.FindBoolDef(kPfRestoreArk, true));
}
