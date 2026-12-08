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

#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/TextView.hpp>

#include <algorithm>

#include <beezer/BevelView.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/PrefsListItem.hpp>
#include <beezer/PrefsViewAdd.hpp>
#include <beezer/PrefsViewExtract.hpp>
#include <beezer/PrefsViewInterface.hpp>
#include <beezer/PrefsViewMisc.hpp>
#include <beezer/PrefsViewPaths.hpp>
#include <beezer/PrefsViewRecent.hpp>
#include <beezer/PrefsViewState.hpp>
#include <beezer/PrefsViewWindows.hpp>
#include <beezer/PrefsWindow.hpp>
#include <beezer/UIConstants.hpp>



PrefsWindow::PrefsWindow()
    : BWindow(gfx::Rect{0, 0, 621, 421}, str(S_PREFERENCES_TITLE), BWindowLook::Titled, BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::NotResizable),
      m_currentPanel(NULL)
{
    AddControls();

    std::vector<std::unique_ptr<PrefsView>> panels;
    panels.push_back(std::make_unique<PrefsViewExtract>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewAdd>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewState>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewWindows>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewPaths>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewRecent>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewInterface>(m_panelFrame));
    panels.push_back(std::make_unique<PrefsViewMisc>(m_panelFrame));

    for (std::unique_ptr<PrefsView>& panel : panels)
    {
        PrefsView* prefPanel = panel.get();
        prefPanel->Load();
        m_backView->AddChild(std::move(panel));
        prefPanel->Hide();
        m_listView->AddItem(std::make_unique<PrefsListItem>(prefPanel->Title(), prefPanel->Bitmap()));
        m_panelList.push_back(prefPanel);
    }

    // Critical order
    m_listView->SetSelectionMessage(std::make_unique<BMessage>(M_PREFS_PANEL_SELECTED));
    m_currentPanel = m_panelList.front();
    m_currentPanel->Show();
    SetActivePanel(m_currentPanel);
    int32 index = std::clamp<int32>(_prefs_misc.FindInt8Def(kPfPrefPanelIndex, 0), 0,
                                    (int32)m_panelList.size() - 1);
    m_listView->Select(index, false);
    m_listView->ScrollToSelection();

    // Center window on-screen
    CenterOnScreen();

    // Restore from prefs
    if (_prefs_windows.FindBoolDef(kPfPrefsWnd, true))
    {
        if (auto frame = _prefs_windows.FindRect(kPfPrefsWndFrame))
            MoveTo({frame->x0, frame->y0});
    }
}



PrefsWindow::~PrefsWindow()
{
    // NewGUI port: the application hears of it here (Haiku's Quit() told it)
    (void)AppMessenger().SendMessage(M_CLOSE_PREFS);
}



bool PrefsWindow::QuitRequested()
{
    (void)_prefs_misc.SetInt8(kPfPrefPanelIndex, (int8)std::max<int32>(m_listView->CurrentSelection(0), 0));
    if (_prefs_windows.FindBoolDef(kPfPrefsWnd, true))
        (void)_prefs_windows.SetRect(kPfPrefsWndFrame, Frame());
    _prefs_misc.WritePrefs();
    _prefs_windows.WritePrefs();
    return BWindow::QuitRequested();
}



void PrefsWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_PREFS_PANEL_SELECTED:
        {
            int32 selectedItem = m_listView->CurrentSelection();
            if (selectedItem >= 0L && selectedItem < (int32)m_panelList.size())
            {
                PrefsView* selectedPanel = m_panelList[selectedItem];
                if (m_currentPanel != selectedPanel)
                    SetActivePanel(selectedPanel);
            }
            else if (m_currentPanel != NULL)
            {
                // Restore selection as user has deselected
                auto found = std::find(m_panelList.begin(), m_panelList.end(), m_currentPanel);
                m_listView->Select((int32)(found - m_panelList.begin()));
                m_listView->ScrollToSelection();
            }
            break;
        }

        case M_SAVE_PREFS:
        {
            for (PrefsView* panel : m_panelList)
                panel->Save();

            (void)PostMessage(kQuitRequested);
            break;
        }

        case M_PREFS_HELP:
        {
            (void)AppMessenger().SendMessage(*message);
            break;
        }

        case M_REVERT:
        {
            m_currentPanel->Load();
            break;
        }

        case M_SWITCH_WINDOW:
        {
            // NewGUI port: the application asks it to come to the front
            Activate(true);
            break;
        }

        default:
            BWindow::MessageReceived(message);
            break;
    }
}



void PrefsWindow::SetActivePanel(PrefsView* activePanel)
{
    m_currentPanel->Hide();
    m_currentPanel = activePanel;

    BString descText = m_currentPanel->Title();
    descText << '\n' << m_currentPanel->Description();
    if (m_descTextView->Text() != descText.String())
    {
        int32 tlen = (int32)strlen(m_currentPanel->Title());
        m_descTextView->SetText(descText.String());
        BFont bold = BFont::Bold();
        BFont plain = BFont::Plain();
        m_descTextView->SetFontAndColor(0, tlen, &bold, kFontAll, &K_DEEP_RED_COLOR);
        m_descTextView->SetFontAndColor(tlen, descText.Length(), &plain, kFontAll, &K_BLACK_COLOR);
    }

    m_currentPanel->Show();
}



void PrefsWindow::AddControls()
{
    auto backView = std::make_unique<BevelView>(Bounds(), "PrefsWindow:backView", btOutset, kFollowAll,
                                                BViewFlag::WillDraw);
    m_backView = backView.get();
    m_backView->SetViewColor(K_BACKGROUND_COLOR);
    AddChild(std::move(backView));

    float margin = K_MARGIN + 2;
    float maxWidth = 140;
    gfx::Rect bounds = Bounds();
    FontHeight fntHt, boldFntHt;
    BFont::Plain().GetHeight(&fntHt);
    BFont::Bold().GetHeight(&boldFntHt);
    float totalHeight = fntHt.ascent + fntHt.descent + fntHt.leading + boldFntHt.ascent + boldFntHt.descent
                        + boldFntHt.leading + 8;

    // The list of pages
    auto listView = std::make_unique<BListView>(gfx::Rect{margin, margin, maxWidth, bounds.y1 - margin},
                                                "PrefsWindow:listView", BListViewType::SingleSelection,
                                                kFollowLeftTop, BViewFlag::WillDraw | BViewFlag::Navigable);
    m_listView = listView.get();
    auto scrollView = std::make_unique<BScrollView>("PrefsWindow:scrollView", std::move(listView), kFollowLeftTop,
                                                    BViewFlag::WillDraw, false, true, BBorderStyle::Fancy);
    gfx::Rect scrollFrame = scrollView->Frame();
    m_backView->AddChild(std::move(scrollView));

    // The page's title and description
    auto descViewDecor = std::make_unique<BevelView>(gfx::Rect{scrollFrame.x1 + margin, margin, bounds.x1 - margin,
                                                               margin + totalHeight + (float)btDeepThickness},
                                                     "PrefsWindow:descViewDecor", btDeep, kFollowLeftTop,
                                                     BViewFlag::WillDraw);
    float border = descViewDecor->EdgeThickness();
    gfx::Rect decorFrame = descViewDecor->Frame();
    auto descTextView = std::make_unique<BTextView>(gfx::Rect{border, border, decorFrame.Width() - border,
                                                              decorFrame.Height() - border},
                                                    "PrefsWindow:descTextView",
                                                    gfx::Rect{2, 2, decorFrame.Width() - 2 * border - 4, 0},
                                                    kFollowLeftTop, BViewFlag::WillDraw);
    m_descTextView = descTextView.get();
    m_descTextView->SetViewColor(gfx::Color::FromRgba8(255, 252, 232, 255));
    m_descTextView->SetStylable(true);
    m_descTextView->MakeEditable(false);
    m_descTextView->MakeSelectable(false);
    descViewDecor->AddChild(std::move(descTextView));
    m_backView->AddChild(std::move(descViewDecor));

    m_panelFrame = gfx::Rect{scrollFrame.x1 + margin, decorFrame.y1 + margin, bounds.x1 - margin,
                             scrollFrame.y1 - K_BUTTON_HEIGHT - margin};

    // The buttons
    float buttonTop = bounds.y1 - K_BUTTON_HEIGHT - margin;
    float left = scrollFrame.x1 + margin;
    auto discardBtn = std::make_unique<BButton>(gfx::Rect{left, buttonTop, left + K_BUTTON_WIDTH, bounds.y1 - margin},
                                                "PrefsWindow:discardBtn", str(S_PREFS_DISCARD),
                                                std::make_unique<BMessage>(kQuitRequested));
    left += K_BUTTON_WIDTH + margin;
    auto saveBtn = std::make_unique<BButton>(gfx::Rect{left, buttonTop, left + K_BUTTON_WIDTH, bounds.y1 - margin},
                                             "PrefsWindow:saveBtn", str(S_PREFS_SAVE),
                                             std::make_unique<BMessage>(M_SAVE_PREFS));
    auto helpBtn = std::make_unique<BButton>(gfx::Rect{bounds.x1 - margin - K_BUTTON_WIDTH, buttonTop,
                                                       bounds.x1 - margin, bounds.y1 - margin},
                                             "PrefsWindow:helpBtn", str(S_HELP),
                                             std::make_unique<BMessage>(M_PREFS_HELP));
    m_backView->AddChild(std::move(saveBtn));
    m_backView->AddChild(std::move(discardBtn));
    m_backView->AddChild(std::move(helpBtn));
}
