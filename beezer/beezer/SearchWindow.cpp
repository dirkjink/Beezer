/*
 * Copyright (c) 2012, Ramshankar (aka Teknomancer)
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
#include <libngui/Box.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Font.hpp>
#include <libngui/GroupView.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <beezer/BitmapPool.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/RegExString/RegExString.hpp>
#include <beezer/SearchWindow.hpp>
#include <beezer/StaticBitmapView.hpp>
#include <beezer/UIConstants.hpp>



SearchWindow::SearchWindow(const BMessenger& callerWindow, const BMessage* loadMessage, const char* archiveName,
                           const std::vector<std::pair<int32, std::string>>& columns)
    : BWindow(gfx::Rect{30, 30, 441, 313}, str(S_SEARCH_WINDOW_TITLE), BWindowLook::Floating,
              BWindowFeel::ModalSubset, BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      m_callerWindow(callerWindow)
{
    (void)AddToSubset(m_callerWindow);

    // Get previous settings (assign default values - for the first time)
    std::string searchText;
    int32 exprType = 2L;
    int32 field = -1;
    bool ignoreCase = true;
    bool invertSearch = false;
    bool addToSelection = false;
    bool searchSelection = false;
    bool allFiles = false;
    bool persistent = false;
    std::optional<gfx::Rect> windowrect;
    if (loadMessage)
    {
        searchText = loadMessage->GetString(kExpr, "");
        exprType = loadMessage->GetInt32(kExprType, exprType);
        field = loadMessage->GetInt32(kSearchField, field);
        ignoreCase = loadMessage->GetBool(kIgnoreCase, ignoreCase);
        invertSearch = loadMessage->GetBool(kInvertSelection, invertSearch);
        addToSelection = loadMessage->GetBool(kAddToSelection, addToSelection);
        searchSelection = loadMessage->GetBool(kSearchSelection, searchSelection);
        allFiles = loadMessage->GetBool(kAllFiles, allFiles);
        persistent = loadMessage->GetBool(kPersistent, persistent);
        if (auto rect = loadMessage->FindRect(kWindowRect))
            windowrect = *rect;
    }
    if (exprType < kStartsWith || exprType > kRegexpMatch)
        exprType = kContains;

    SharedBitmap searchBmp = BitmapPool::LoadAppVector("Img:SearchArchive", 32, 32);

    // Add icon view, make it hold the search picture
    auto searchBmpView = std::make_unique<StaticBitmapView>(gfx::Rect{0, 0, 32, 32}, "SearchWindow:searchBmpView",
                                                            searchBmp);

    // Add the file name string view (align it vertically with the icon view)
    auto fileNameStr = std::make_unique<BStringView>("SearchWindow:FileNameView", archiveName);
    fileNameStr->SetFont(BFont::Bold());

    // The columns the archiver has information for - no point in searching the others
    auto columnMenu = std::make_unique<BPopUpMenu>("");
    int32 marked = 0;
    for (const auto& [fieldIndex, title] : columns)
    {
        if (fieldIndex == field)
            marked = (int32)m_fields.size();
        m_fields.push_back(fieldIndex);
        columnMenu->AddItem(std::make_unique<BMenuItem>(title, nullptr));
    }
    columnMenu->SetLabelFromMarked(true);
    if (columnMenu->CountItems() > 0)
        columnMenu->ItemAt(marked)->SetMarked(true);
    auto columnField = std::make_unique<BMenuField>("SearchWindow:ColumnField", str(S_SEARCH_COLUMN),
                                                    std::move(columnMenu));
    m_columnField = columnField.get();

    // Setup the match type and the match type menu
    auto matchMenu = std::make_unique<BPopUpMenu>("");
    for (const char* label : {str(S_SEARCH_STARTS_WITH), str(S_SEARCH_ENDS_WITH), str(S_SEARCH_CONTAINS),
                              str(S_SEARCH_WILDCARD_EXPRESSION), str(S_SEARCH_REGULAR_EXPRESSION)})
    {
        matchMenu->AddItem(std::make_unique<BMenuItem>(label, nullptr));
    }
    matchMenu->SetLabelFromMarked(true);
    matchMenu->ItemAt(exprType)->SetMarked(true);
    auto matchField = std::make_unique<BMenuField>("SearchWindow:MatchField", "", std::move(matchMenu));
    m_matchField = matchField.get();

    // Setup the 'search for' text control
    auto searchTextControl = std::make_unique<BTextControl>("SearchWindow:SearchTextControl", "", searchText,
                                                            nullptr);
    m_searchTextControl = searchTextControl.get();
    m_searchTextControl->SetModificationMessage(std::make_unique<BMessage>(M_SEARCH_TEXT_MODIFIED));
    BTextView* textView = m_searchTextControl->TextView();

    // Disallow the below meta keys as they aren't valid search text characters
    for (char key : {keys::kEscape, keys::kInsert, keys::kTab, keys::kFunctionKey, keys::kDelete,
                       keys::kPageUp, keys::kPageDown, keys::kHome, keys::kEnd})
    {
        textView->DisallowChar(static_cast<unsigned char>(key));
    }

    // The scope: radio buttons in a group box
    auto allEntriesOpt = std::make_unique<BRadioButton>("SearchWindow:AllEntriesOpt", str(S_SEARCH_ALL_ENTRIES),
                                                        std::make_unique<BMessage>(M_ALL_ENTRIES));
    m_allEntriesOpt = allEntriesOpt.get();
    auto visibleEntriesOpt = std::make_unique<BRadioButton>("SearchWindow:VisibleEntriesOpt",
                                                            str(S_SEARCH_VISIBLE_ENTRIES),
                                                            std::make_unique<BMessage>(M_VISIBLE_ENTRIES));
    m_visibleEntriesOpt = visibleEntriesOpt.get();
    auto selEntriesOpt = std::make_unique<BRadioButton>("SearchWindow:SelectedEntriesOpt",
                                                        str(S_SEARCH_SELECTED_ENTRIES),
                                                        std::make_unique<BMessage>(M_SELECTED_ENTRIES));
    m_selEntriesOpt = selEntriesOpt.get();
    if (searchSelection)
        m_selEntriesOpt->SetValue(kControlOn);
    else if (allFiles)
        m_allEntriesOpt->SetValue(kControlOn);
    else
        m_visibleEntriesOpt->SetValue(kControlOn);

    auto scopeGroup = std::make_unique<BGroupView>(BOrientation::Vertical, 0);
    BLayoutBuilder::Group<>(scopeGroup.get())
        .Add(std::move(allEntriesOpt))
        .Add(std::move(visibleEntriesOpt))
        .Add(std::move(selEntriesOpt))
        .SetInsets(K_MARGIN, K_MARGIN, K_MARGIN, K_MARGIN);
    auto scopeBox = std::make_unique<BBox>("SearchWindow:ScopeBox", BViewFlag::WillDraw | BViewFlag::FrameEvents,
                                           BBorderStyle::Fancy, std::move(scopeGroup));
    scopeBox->SetLabel(str(S_SEARCH_SEARCH));

    // The options: check boxes in a group box
    auto addToSelChk = std::make_unique<BCheckBox>("SearchWindow:AddSelChk", str(S_SEARCH_ADD_TO_SELECTION),
                                                   nullptr);
    m_addToSelChk = addToSelChk.get();
    m_addToSelChk->SetValue(addToSelection ? kControlOn : kControlOff);
    auto ignoreCaseChk = std::make_unique<BCheckBox>("SearchWindow:IgnoreCaseChk", str(S_SEARCH_IGNORE_CASE),
                                                     nullptr);
    m_ignoreCaseChk = ignoreCaseChk.get();
    m_ignoreCaseChk->SetValue(ignoreCase ? kControlOn : kControlOff);
    auto invertChk = std::make_unique<BCheckBox>("SearchWindow:InvertChk", str(S_SEARCH_INVERT), nullptr);
    m_invertChk = invertChk.get();
    m_invertChk->SetValue(invertSearch ? kControlOn : kControlOff);

    auto optionsGroup = std::make_unique<BGroupView>(BOrientation::Vertical, 0);
    BLayoutBuilder::Group<>(optionsGroup.get())
        .Add(std::move(addToSelChk))
        .Add(std::move(ignoreCaseChk))
        .Add(std::move(invertChk))
        .SetInsets(K_MARGIN, K_MARGIN, K_MARGIN, K_MARGIN);
    auto optionsBox = std::make_unique<BBox>("SearchWindow:OptionsBox",
                                             BViewFlag::WillDraw | BViewFlag::FrameEvents, BBorderStyle::Fancy,
                                             std::move(optionsGroup));
    optionsBox->SetLabel(str(S_SEARCH_OPTIONS));

    // The search button and whether the window stays after a search
    auto searchBtn = std::make_unique<BButton>("SearchWindow:SearchBtn", str(S_SEARCH),
                                               std::make_unique<BMessage>(M_SEARCH_CLICKED));
    m_searchBtn = searchBtn.get();
    m_searchBtn->SetEnabled(searchText.empty() == false);
    auto persistentChk = std::make_unique<BCheckBox>("SearchWindow:CloseChk", str(S_SEARCH_PERSISTENT), nullptr);
    m_persistentChk = persistentChk.get();
    m_persistentChk->SetValue(persistent ? kControlOn : kControlOff);

    BLayoutBuilder::Group<>(this, BOrientation::Vertical)
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(searchBmpView), 0)
            .Add(std::move(fileNameStr), 0)
            .AddGlue()
            .SetInsets(K_MARGIN, K_MARGIN, K_MARGIN, K_MARGIN)
        .End()
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(columnField))
            .Add(std::move(matchField))
        .End()
        .Add(std::move(searchTextControl))
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(scopeBox))
            .Add(std::move(optionsBox))
        .End()
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(persistentChk))
            .Add(std::move(searchBtn))
        .End()
        .SetInsets(4 * K_MARGIN, 2 * K_MARGIN, 4 * K_MARGIN, 2 * K_MARGIN);

    SetDefaultButton(m_searchBtn);
    if (m_selEntriesOpt->Value() == kControlOn)
        PostMessage(M_SELECTED_ENTRIES);
    m_searchTextControl->MakeFocus(true);

    // Center window on-screen
    CenterOnScreen();

    // Move according to the previous position (if any)
    if (windowrect.has_value() && windowrect->x0 > 0)
    {
        MoveTo({windowrect->x0, windowrect->y0});
        ResizeTo(windowrect->Width(), windowrect->Height());
    }

    // Assign tooltips
    SetToolTips();
}



SearchWindow::~SearchWindow()
{
    // NewGUI port: the caller hears of the closing with the settings (Haiku's Quit() told it)
    BMessage msg;
    GetSettings(msg, M_SEARCH_CLOSED);
    (void)m_callerWindow.SendMessage(msg);
}



void SearchWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_SEARCH_TEXT_MODIFIED:
        {
            m_searchBtn->SetEnabled(m_searchTextControl->TextView()->Text().empty() == false);
            break;
        }

        case M_ALL_ENTRIES: case M_VISIBLE_ENTRIES:
        {
            if (m_addToSelChk->Label() != str(S_SEARCH_ADD_TO_SELECTION))
            {
                m_addToSelChk->SetToolTip(str(S_SEARCH_ADD_TO_SELECTION_BH));
                m_addToSelChk->SetLabel(str(S_SEARCH_ADD_TO_SELECTION));
            }
            break;
        }

        case M_SELECTED_ENTRIES:
        {
            if (m_addToSelChk->Label() != str(S_SEARCH_DESELECT_UNMATCHED_ENTRIES))
            {
                m_addToSelChk->SetToolTip(str(S_SEARCH_DESELECT_UNMATCHED_ENTRIES_BH));
                m_addToSelChk->SetLabel(str(S_SEARCH_DESELECT_UNMATCHED_ENTRIES));
            }
            break;
        }

        case M_SEARCH_CLICKED:
        {
            if (m_searchTextControl->TextView()->Text().empty())
            {
                // Shouldn't really come here
                m_searchBtn->SetEnabled(false);
                break;
            }

            BMessage msg;
            GetSettings(msg, M_SEARCH);
            (void)m_callerWindow.SendMessage(msg);
            if (msg.GetBool(kPersistent, false) == false)
                (void)PostMessage(kQuitRequested);
            break;
        }

        default:
            BWindow::MessageReceived(message);
            break;
    }
}



int32 SearchWindow::ExpressionType() const
{
    // Return the expression code from the menu field object m_matchField
    int32 index = m_matchField->Menu()->FindMarkedIndex();
    if (index < kStartsWith || index > kRegexpMatch)
        return kNone;

    return index;
}



int32 SearchWindow::Field() const
{
    // The field of the column that is selected in the m_columnField menu
    int32 index = m_columnField->Menu()->FindMarkedIndex();
    return index >= 0 && index < (int32)m_fields.size() ? m_fields[index] : 0;
}



void SearchWindow::SetToolTips()
{
    m_allEntriesOpt->SetToolTip(str(S_SEARCH_ALL_ENTRIES_BH));
    m_visibleEntriesOpt->SetToolTip(str(S_SEARCH_VISIBLE_ENTRIES_BH));
    m_selEntriesOpt->SetToolTip(str(S_SEARCH_SELECTED_ENTRIES_BH));
    m_addToSelChk->SetToolTip(str(S_SEARCH_ADD_TO_SELECTION_BH));
    m_ignoreCaseChk->SetToolTip(str(S_SEARCH_IGNORE_CASE_BH));
    m_invertChk->SetToolTip(str(S_SEARCH_INVERT_BH));
    m_searchTextControl->SetToolTip(str(S_SEARCH_FOR_BH));
    m_matchField->SetToolTip(str(S_SEARCH_MATCH_BH));
    m_columnField->SetToolTip(str(S_SEARCH_COLUMN_BH));
    m_persistentChk->SetToolTip(str(S_SEARCH_PERSISTENT_BH));
}



void SearchWindow::GetSettings(BMessage& msg, uint32 msgwhat) const
{
    msg.what = msgwhat;
    (void)msg.AddInt32(kExprType, ExpressionType());
    (void)msg.AddString(kExpr, m_searchTextControl->TextView()->Text());
    (void)msg.AddInt32(kSearchField, Field());
    (void)msg.AddBool(kIgnoreCase, m_ignoreCaseChk->Value() == kControlOn);
    (void)msg.AddBool(kInvertSelection, m_invertChk->Value() == kControlOn);
    (void)msg.AddBool(kAddToSelection, m_addToSelChk->Value() == kControlOn);
    (void)msg.AddBool(kSearchSelection, m_selEntriesOpt->Value() == kControlOn);
    (void)msg.AddBool(kAllFiles, m_allEntriesOpt->Value() == kControlOn);
    (void)msg.AddBool(kPersistent, m_persistentChk->Value() == kControlOn);
    (void)msg.AddRect(kWindowRect, Frame());
}
