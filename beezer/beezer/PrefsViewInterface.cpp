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
#include <File.h>

#include <libngui/ColorControl.hpp>

#include <vector>

#include <beezer/BevelView.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/PrefsViewInterface.hpp>

#define M_COLOR_CHANGE        'clch'
#define M_ITEM_CHANGE        'itch'



namespace {


// The main window's settings file (K_SETTINGS_MAINWINDOW): this page shows and changes some of
// its defaults, the rest stays (Haiku's version read and wrote it the same way)
BString MainWindowSettingsPath()
{
    BString path = SettingsDirectory();
    path << "/" << K_SETTINGS_MAINWINDOW;
    return path;
}


BMessage ReadMainWindowSettings()
{
    BMessage msg;
    BFile file(MainWindowSettingsPath().String(), B_READ_ONLY);
    off_t size = 0;
    if (file.InitCheck() == B_OK && file.GetSize(&size) == B_OK && size > 0 && size < 1024L * 1024L)
    {
        std::vector<std::byte> data((size_t)size);
        if (file.Read(data.data(), data.size()) == (ssize_t)data.size())
            (void)msg.Unflatten(data);
    }
    return msg;
}


} // namespace



PrefsViewInterface::PrefsViewInterface(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_INTERFACE), str(S_PREFS_DESC_INTERFACE))
{
    SetBitmap(BitmapPool::LoadAppVector("Img:Prefs_Interface", 20, 20));
    Render();
}



void PrefsViewInterface::Render()
{
    auto section = [this](float top, const char* text)
    {
        auto view = std::make_unique<BStringView>(gfx::Rect{m_margin, top, m_margin + 1, top + 1}, "", text);
        view->SetFont(m_sectionFont);
        view->ResizeToPreferred();
        return Add(std::move(view));
    };
    auto checkBox = [this](float left, float top, const char* name, const char* label)
    {
        auto box = std::make_unique<BCheckBox>(gfx::Rect{left, top, left + 1, top + 1}, name, label, nullptr);
        box->ResizeToPreferred();
        return Add(std::move(box));
    };

    m_fullLengthBarsChk = checkBox(m_margin, m_margin, "PrefsViewInterface:fullLenBars",
                                   str(S_PREFS_INTERFACE_FULLBARS));
    BStringView* colorStrView = section(m_fullLengthBarsChk->Frame().y1 + m_margin + 2 * m_vGap,
                                        str(S_PREFS_INTERFACE_COLORS));

    // The color well: the chosen color in a frame
    float top = colorStrView->Frame().y1 + m_margin;
    auto outerView = std::make_unique<BevelView>(gfx::Rect{3 * m_margin, top, 3 * m_margin + 31, top + 31},
                                                 "PrefsViewInterface:outerView", btDeep, kFollowLeftTop,
                                                 BViewFlag::WillDraw);
    float boundary = outerView->EdgeThickness();
    gfx::Rect outerFrame = outerView->Frame();
    auto colorWell = std::make_unique<BView>(gfx::Rect{boundary, boundary, outerFrame.Width() - boundary,
                                                       outerFrame.Height() - boundary},
                                             "PrefsViewInterface:colorWell", kFollowLeftTop, BViewFlag::WillDraw);
    m_colorWell = colorWell.get();
    m_colorWell->SetViewColor(K_BLACK_COLOR);
    outerView->AddChild(std::move(colorWell));
    Add(std::move(outerView));

    // Which color the control sets
    auto colorPopUp = std::make_unique<BPopUpMenu>("");
    m_colorPopUp = colorPopUp.get();
    m_colorPopUp->AddItem(std::make_unique<BMenuItem>(str(S_PREFS_INTERFACE_ACTFORE),
                                                      std::make_unique<BMessage>(M_ITEM_CHANGE)));
    m_colorPopUp->AddItem(std::make_unique<BMenuItem>(str(S_PREFS_INTERFACE_ACTBACK),
                                                      std::make_unique<BMessage>(M_ITEM_CHANGE)));
    m_colorPopUp->SetLabelFromMarked(true);
    m_colorField = Add(std::make_unique<BMenuField>(gfx::Rect{outerFrame.x1 + 3 * m_margin, outerFrame.y0 + 2,
                                                              Bounds().x1 - m_margin, outerFrame.y0 + 3},
                                                    "PrefsViewInterface:colorField", "", std::move(colorPopUp)));
    m_colorField->SetDivider(0);
    m_colorField->ResizeToPreferred();

    auto colorControl = std::make_unique<BColorControl>(
        gfx::Point{3 * m_margin, std::max(m_colorField->Frame().y1, outerFrame.y1) + m_margin + 2},
        BColorControlLayout::Cells32x8, 8, "PrefsViewInterface:colorControl",
        std::make_unique<BMessage>(M_COLOR_CHANGE));
    m_colorControl = Add(std::move(colorControl));

    // The main window's defaults
    BStringView* defStrView = section(m_colorControl->Frame().y1 + 2 * m_margin + 2 * m_vGap,
                                      str(S_PREFS_INTERFACE_DEFAULTS));
    m_toolbarChk = checkBox(3 * m_margin, defStrView->Frame().y1 + m_vGap, "PrefsViewInterface:toolbarChk",
                            str(S_PREFS_INTERFACE_TOOLBAR));
    m_infobarChk = checkBox(3 * m_margin, m_toolbarChk->Frame().y1 + m_vGap, "PrefsViewInterface:infoBarChk",
                            str(S_PREFS_INTERFACE_INFOBAR));
    m_actionLogChk = checkBox(3 * m_margin, m_infobarChk->Frame().y1 + m_vGap, "PrefsViewInterface:actionLogChk",
                              str(S_PREFS_INTERFACE_ACTION_LOG));

    auto foldingPopUp = std::make_unique<BPopUpMenu>("");
    m_foldingPopUp = foldingPopUp.get();
    for (const char* label : {str(S_SETTINGS_FOLDING_NONE), str(S_SETTINGS_FOLDING_ONE),
                              str(S_SETTINGS_FOLDING_TWO), str(S_SETTINGS_FOLDING_ALL)})
    {
        m_foldingPopUp->AddItem(std::make_unique<BMenuItem>(label, nullptr));
    }
    m_foldingPopUp->ItemAt(3)->SetMarked(true);
    float maxW = std::max({StringWidth(str(S_PREFS_INTERFACE_INFOBAR)), StringWidth(str(S_PREFS_INTERFACE_TOOLBAR)),
                           StringWidth(str(S_PREFS_INTERFACE_ACTION_LOG))});
    maxW += 5 * m_margin + 30;
    gfx::Rect toolbarFrame = m_toolbarChk->Frame();
    m_foldingField = Add(std::make_unique<BMenuField>(gfx::Rect{toolbarFrame.x0 + maxW, toolbarFrame.y0,
                                                                Bounds().x1 - m_margin, toolbarFrame.y0 + 1},
                                                      "PrefsViewInterface:foldingField", str(S_PREFS_INTERFACE_FOLDING),
                                                      std::move(foldingPopUp)));
    m_foldingField->SetDivider(StringWidth(str(S_PREFS_INTERFACE_FOLDING)) + 10);
    m_foldingField->ResizeToPreferred();
    AddRevertButton();
}



void PrefsViewInterface::Save()
{
    (void)_prefs_interface.SetBool(kPfFullLengthBars, IsChecked(m_fullLengthBarsChk));
    _prefs_interface.SetColor(kPfActFore, m_actFore);
    _prefs_interface.SetColor(kPfActBack, m_actBack);
    (void)_prefs_interface.SetInt16(kPfColorIndex, (int16)m_colorPopUp->FindMarkedIndex());
    _prefs_interface.WritePrefs();

    // A sort of hack: the main window's settings file gets the defaults of this page, its other
    // fields (such as Window size and position, columns etc.) remain unchanged
    BMessage msg = ReadMainWindowSettings();
    (void)msg.SetBool(kToolBar, IsChecked(m_toolbarChk));
    (void)msg.SetBool(kInfoBar, IsChecked(m_infobarChk));
    (void)msg.SetBool(kSplitter, IsChecked(m_actionLogChk));
    (void)msg.SetInt8(kFolding, (int8)m_foldingPopUp->FindMarkedIndex());
    if (auto flattened = msg.Flatten())
    {
        BFile writeFile(MainWindowSettingsPath().String(), B_ERASE_FILE | B_CREATE_FILE | B_READ_WRITE);
        (void)writeFile.Write(flattened->data(), flattened->size());
    }
}



void PrefsViewInterface::Load()
{
    m_fullLengthBarsChk->SetValue(_prefs_interface.FindBoolDef(kPfFullLengthBars, false));
    if (BMenuItem* item = m_colorPopUp->ItemAt(_prefs_interface.FindInt16Def(kPfColorIndex, 0)))
        item->SetMarked(true);
    m_actFore = _prefs_interface.FindColorDef(kPfActFore, K_ACTIVE_FORE_COLOR);
    m_actBack = _prefs_interface.FindColorDef(kPfActBack, K_ACTIVE_SELECT_COLOR);
    if (BMenuItem* item = m_colorPopUp->FindMarked())
        UpdateColorControl(item);

    // The main window's defaults from its settings file
    BMessage msg = ReadMainWindowSettings();
    m_toolbarChk->SetValue(msg.GetBool(kToolBar, true));
    m_infobarChk->SetValue(msg.GetBool(kInfoBar, true));
    m_actionLogChk->SetValue(msg.GetBool(kSplitter, true));
    if (BMenuItem* item = m_foldingPopUp->ItemAt(msg.GetInt8(kFolding, 3)))
        item->SetMarked(true);
}



void PrefsViewInterface::AttachedToWindow()
{
    m_colorControl->SetTarget(BMessenger(this));
    m_colorPopUp->SetTargetForItems(BMessenger(this));
    PrefsView::AttachedToWindow();
}



void PrefsViewInterface::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_COLOR_CHANGE:
        {
            BMenuItem* item = m_colorPopUp->FindMarked();
            if (!item)
                break;

            if (item->Label() == str(S_PREFS_INTERFACE_ACTFORE))
                m_actFore = m_colorControl->ValueAsColor();
            else if (item->Label() == str(S_PREFS_INTERFACE_ACTBACK))
                m_actBack = m_colorControl->ValueAsColor();
            UpdateColorWell();
            break;
        }

        case M_ITEM_CHANGE:
        {
            // the menu's item (on this window's thread)
            BMenuItem* item = static_cast<BMenuItem*>(const_cast<void*>(message->GetPointer("source", NULL)));
            if (item)
                UpdateColorControl(item);
            break;
        }

        default:
            PrefsView::MessageReceived(message);
            break;
    }
}



void PrefsViewInterface::UpdateColorWell()
{
    m_colorWell->SetViewColor(m_colorControl->ValueAsColor());
    m_colorWell->Invalidate();
}



void PrefsViewInterface::UpdateColorControl(BMenuItem* item)
{
    if (item->Label() == str(S_PREFS_INTERFACE_ACTFORE))
        m_colorControl->SetValue(m_actFore);
    else if (item->Label() == str(S_PREFS_INTERFACE_ACTBACK))
        m_colorControl->SetValue(m_actBack);
    UpdateColorWell();
}
