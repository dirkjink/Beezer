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

#include <algorithm>

#include <beezer/AppConstants.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/UIConstants.hpp>
#include <beezer/PrefsViewRecent.hpp>



PrefsViewRecent::PrefsViewRecent(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_RECENT), str(S_PREFS_DESC_RECENT))
{
    SetBitmap(BitmapPool::LoadAppVector("Img:Prefs_Recent", 20, 20));
    Render();
}



void PrefsViewRecent::Render()
{
    auto section = [this](float top, const char* text)
    {
        auto view = std::make_unique<BStringView>(gfx::Rect{m_margin, top, m_margin + 1, top + 1}, "", text);
        view->SetFont(m_sectionFont);
        view->ResizeToPreferred();
        return Add(std::move(view));
    };
    auto number = [this](float top, const char* name, const char* label)
    {
        float strW = StringWidth(label) + 6;
        auto control = std::make_unique<BTextControl>(gfx::Rect{3 * m_margin, top,
                                                                3 * m_margin + strW + StringWidth("WWW") + 8,
                                                                top + 1},
                                                      name, label, "", nullptr);
        control->TextView()->SetMaxBytes(2);
        control->TextView()->DisallowChar(keys::kInsert);
        control->SetDivider(strW);
        return Add(std::move(control));
    };

    BStringView* arkStrView = section(m_margin, str(S_PREFS_RECENT_ARCHIVES));
    m_recentArkView = number(arkStrView->Frame().y1 + m_vGap + 2, "PrefsViewRecent:recentArkView",
                             str(S_PREFS_RECENT_NUMARK));
    float top = m_recentArkView->Frame().y1 + m_vGap + 2;
    auto showPathChk = std::make_unique<BCheckBox>(gfx::Rect{3 * m_margin, top, 3 * m_margin + 1, top + 1},
                                                   "PrefsViewRecent:showPathChk", str(S_PREFS_RECENT_SHOWPATH),
                                                   nullptr);
    showPathChk->ResizeToPreferred();
    m_showPathChk = Add(std::move(showPathChk));
    BStringView* extStrView = section(m_showPathChk->Frame().y1 + m_vGap + 8, str(S_PREFS_RECENT_EXTRACTS));
    m_recentExtView = number(extStrView->Frame().y1 + m_vGap + 2, "PrefsViewRecent:recentExtView",
                             str(S_PREFS_RECENT_NUMEXT));
    AddRevertButton();
}



void PrefsViewRecent::Save()
{
    (void)_prefs_recent.SetBool(kPfShowPathInRecent, IsChecked(m_showPathChk));
    (void)_prefs_recent.SetInt8(kPfNumRecentArk, (int8)abs(atoi(std::string(m_recentArkView->Text()).c_str())));
    (void)_prefs_recent.SetInt8(kPfNumRecentExt, (int8)abs(atoi(std::string(m_recentExtView->Text()).c_str())));
    // NewGUI port: the recent settings (Haiku's version wrote the state settings here)
    _prefs_recent.WritePrefs();
}



void PrefsViewRecent::Load()
{
    m_showPathChk->SetValue(_prefs_recent.FindBoolDef(kPfShowPathInRecent, false));
    BString buf;
    buf << _prefs_recent.FindInt8Def(kPfNumRecentArk, 10);
    m_recentArkView->SetText(buf.String());
    buf = "";
    buf << _prefs_recent.FindInt8Def(kPfNumRecentExt, 5);
    m_recentExtView->SetText(buf.String());
}
