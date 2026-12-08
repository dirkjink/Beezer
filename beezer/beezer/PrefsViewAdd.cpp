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
#include <beezer/PrefsViewAdd.hpp>

#define M_WARN               'warn'



PrefsViewAdd::PrefsViewAdd(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_ADD), str(S_PREFS_DESC_ADD))
{
    SetBitmap(BitmapPool::LoadAppVector("Img:Prefs_Add", 20, 20));
    Render();
}



void PrefsViewAdd::Render()
{
    auto replaceMenu = std::make_unique<BPopUpMenu>("");
    m_replaceMenu = replaceMenu.get();
    for (const char* label : {str(S_PREFS_ADD_NEVER), str(S_PREFS_ADD_ASKUSER), str(S_PREFS_ADD_ALWAYS),
                              str(S_PREFS_ADD_BYDATE)})
    {
        m_replaceMenu->AddItem(std::make_unique<BMenuItem>(label, nullptr));
    }
    m_replaceField = Add(std::make_unique<BMenuField>(gfx::Rect{m_margin, m_margin, Bounds().x1 - m_margin,
                                                                m_margin + 1},
                                                      "PrefsViewAdd:replaceField", str(S_PREFS_ADD_REPLACE),
                                                      std::move(replaceMenu)));
    m_replaceField->SetDivider(StringWidth(str(S_PREFS_ADD_REPLACE)) + StringWidth("W"));
    // as high as it needs, as wide as the page (Haiku's version did not shrink it either)
    m_replaceField->ResizeToPreferred();
    m_replaceField->ResizeTo(Bounds().x1 - 2 * m_margin, m_replaceField->Frame().Height());

    float top = m_replaceField->Frame().y1 + 2 * m_margin;
    auto warnMBChk = std::make_unique<BCheckBox>(gfx::Rect{m_margin, top, m_margin + 1, top + 1},
                                                 "PrefsViewAdd:warnMBChk", str(S_PREFS_ADD_WARNMB),
                                                 std::make_unique<BMessage>(M_WARN));
    warnMBChk->ResizeToPreferred();
    m_warnMBChk = Add(std::move(warnMBChk));

    gfx::Rect warnFrame = m_warnMBChk->Frame();
    m_mbView = Add(std::make_unique<BTextControl>(gfx::Rect{warnFrame.x1, warnFrame.y0 - 2,
                                                            warnFrame.x1 + StringWidth("88888") + 8, warnFrame.y0},
                                                  "PrefsViewAdd:mbView", "", "", nullptr));
    m_mbView->TextView()->DisallowChar(keys::kInsert);
    m_mbView->TextView()->SetMaxBytes(4);
    m_mbView->SetDivider(0);

    auto mbStrView = std::make_unique<BStringView>(gfx::Rect{m_mbView->Frame().x1 + 4, warnFrame.y0 + 1,
                                                             m_mbView->Frame().x1 + 5, warnFrame.y0 + 2},
                                                   "PrefsViewAdd:mbStrView", str(S_PREFS_ADD_MB));
    mbStrView->ResizeToPreferred();
    Add(std::move(mbStrView));

    top = std::max(warnFrame.y1, m_mbView->Frame().y1) + m_vGap;
    auto dropChk = std::make_unique<BCheckBox>(gfx::Rect{m_margin, top, m_margin + 1, top + 1},
                                               "PrefsViewAdd:dropChk", str(S_PREFS_CONFIRM_DROP), nullptr);
    dropChk->ResizeToPreferred();
    m_dropChk = Add(std::move(dropChk));

    top = m_dropChk->Frame().y1 + m_vGap;
    auto sortChk = std::make_unique<BCheckBox>(gfx::Rect{m_margin, top, m_margin + 1, top + 1},
                                               "PrefsViewAdd:sortChk", str(S_PREFS_ADD_SORT), nullptr);
    sortChk->ResizeToPreferred();
    m_sortChk = Add(std::move(sortChk));
    AddRevertButton();
}



void PrefsViewAdd::AttachedToWindow()
{
    m_warnMBChk->SetTarget(BMessenger(this));
    PrefsView::AttachedToWindow();
}



void PrefsViewAdd::Save()
{
    (void)_prefs_add.SetInt8(kPfReplaceFiles, (int8)m_replaceMenu->FindMarkedIndex());
    (void)_prefs_add.SetBool(kPfWarnBeforeAdd, IsChecked(m_warnMBChk));
    (void)_prefs_add.SetInt16(kPfWarnAmount, (int16)abs(atoi(std::string(m_mbView->Text()).c_str())));
    (void)_prefs_add.SetBool(kPfSortAfterAdd, IsChecked(m_sortChk));
    (void)_prefs_add.SetBool(kPfConfirmDropAdd, IsChecked(m_dropChk));
    // NewGUI port: the add settings (Haiku's version wrote the state settings here)
    _prefs_add.WritePrefs();
}



void PrefsViewAdd::Load()
{
    if (BMenuItem* item = m_replaceMenu->ItemAt(_prefs_add.FindInt8Def(kPfReplaceFiles, 1)))
        item->SetMarked(true);
    bool warn = _prefs_add.FindBoolDef(kPfWarnBeforeAdd, true);
    m_warnMBChk->SetValue(warn);
    ToggleMBView(warn);

    BString buf;
    buf << _prefs_add.FindInt16Def(kPfWarnAmount, 100);
    m_mbView->SetText(buf.String());
    m_sortChk->SetValue(_prefs_add.FindBoolDef(kPfSortAfterAdd, true));
    m_dropChk->SetValue(_prefs_add.FindBoolDef(kPfConfirmDropAdd, true));
}



void PrefsViewAdd::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_WARN:
        {
            ToggleMBView(m_warnMBChk->Value() == kControlOn);
            break;
        }

        default:
            PrefsView::MessageReceived(message);
            break;
    }
}



void PrefsViewAdd::ToggleMBView(bool enable)
{
    m_mbView->SetEnabled(enable);
}
