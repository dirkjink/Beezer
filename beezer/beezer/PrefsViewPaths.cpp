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

#include <libngui/Alert.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <algorithm>

#include <beezer/BitmapPool.hpp>
#include <beezer/ImageButton.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/PrefsViewPaths.hpp>
#include <libbeezer/Shared.hpp>
#include <beezer/UIConstants.hpp>

#define M_PATH_SELECTED               'pths'
#define M_SELECT_OPEN_PATH           'sopp'
#define M_SELECT_ADD_PATH           'sadp'
#define M_SELECT_EXTRACT_PATH        'setp'
#define M_USE_DIR                  'used'
#define M_ARK_DIR                  'arkd'
#define M_ADD_CLICKED               'addd'
#define M_REMOVE_CLICKED           'remc'

// NewGUI port: which control the chosen folder goes to (Haiku's version had pointers in the panel's
// message): the command that asked for it
const char* const kPathTarget = "bzr:path_target";



PrefsViewPaths::PrefsViewPaths(gfx::Rect frame)
    : PrefsView(frame, str(S_PREFS_TITLE_PATHS), str(S_PREFS_DESC_PATHS))
{
    SetBitmap(BitmapPool::LoadSystemVector("application/x-vnd.Be-directory", 20, 20));
    Render();
}



PrefsViewPaths::~PrefsViewPaths()
{
}



void PrefsViewPaths::Render()
{
    float right = Bounds().x1;
    auto section = [this](float left, float top, const char* text)
    {
        auto view = std::make_unique<BStringView>(gfx::Rect{left, top, left + 1, top + 1}, "", text);
        view->SetFont(m_sectionFont);
        view->ResizeToPreferred();
        return Add(std::move(view));
    };

    BStringView* defaultStrView = section(m_margin, m_margin, str(S_PREFS_PATHS_DEFAULT));

    float divider = std::max({StringWidth(str(S_PREFS_PATHS_OPEN)), StringWidth(str(S_PREFS_PATHS_ADD)),
                              StringWidth(str(S_PREFS_PATHS_EXTRACT))}) + 8;
    BString buttonText = str(S_PREFS_PATHS_SELECT);
    buttonText << "...";
    float fieldRight = right - (2 * m_margin) - K_BUTTON_WIDTH;

    // A text field for a folder with its "Select..." button
    auto pathField = [&](float left, float top, const char* name, const char* label, uint32 command,
                         BButton** button)
    {
        auto control = std::make_unique<BTextControl>(gfx::Rect{left, top, fieldRight, top + 1}, name,
                                                      label != NULL ? label : "", "", nullptr);
        if (label != NULL)
        {
            control->SetDivider(divider);
            control->SetAlignment(BHorizontalAlignment::Right, BHorizontalAlignment::Left);
        }
        else
            control->SetDivider(0);
        control->TextView()->DisallowChar(keys::kInsert);
        BTextControl* added = Add(std::move(control));
        gfx::Rect frame = added->Frame();
        *button = Add(std::make_unique<BButton>(gfx::Rect{frame.x1 + m_margin, frame.y0 - 4,
                                                          frame.x1 + m_margin + K_BUTTON_WIDTH,
                                                          frame.y0 - 4 + K_BUTTON_HEIGHT},
                                                std::string(name) + "Btn", buttonText.String(),
                                                std::make_unique<BMessage>(command)));
        return added;
    };

    m_openPathView = pathField(3 * m_margin, defaultStrView->Frame().y1 + m_vGap + 6, "PrefsViewPaths:openPathView",
                               str(S_PREFS_PATHS_OPEN), M_SELECT_OPEN_PATH, &m_openPathBtn);
    m_addPathView = pathField(3 * m_margin, m_openPathView->Frame().y1 + m_vGap + 6, "PrefsViewPaths:addPathView",
                              str(S_PREFS_PATHS_ADD), M_SELECT_ADD_PATH, &m_addPathBtn);

    // Where to extract: beside the archive or in a folder
    float top = m_addPathView->Frame().y1 + 2 * m_vGap + 10;
    auto extractStrView = std::make_unique<BStringView>(gfx::Rect{3 * m_margin, top, 3 * m_margin + 1, top + 1},
                                                        "PrefsViewPaths:extractStrView", str(S_PREFS_PATHS_EXTRACT));
    extractStrView->ResizeToPreferred();
    BStringView* extractStr = Add(std::move(extractStrView));

    top = extractStr->Frame().y1 + m_vGap;
    float left = extractStr->Frame().x0 + 3 * m_margin;
    auto arkDirOpt = std::make_unique<BRadioButton>(gfx::Rect{left, top, left + 1, top + 1}, "PrefsViewPaths:arkDirOpt",
                                                    str(S_PREFS_PATHS_ARKDIR), std::make_unique<BMessage>(M_ARK_DIR));
    arkDirOpt->ResizeToPreferred();
    m_arkDirOpt = Add(std::move(arkDirOpt));
    top = m_arkDirOpt->Frame().y1 + m_vGap + 1;
    auto useDirOpt = std::make_unique<BRadioButton>(gfx::Rect{left, top, left + 1, top + 1}, "PrefsViewPaths:useDirOpt",
                                                    str(S_PREFS_PATHS_USEDIR), std::make_unique<BMessage>(M_USE_DIR));
    useDirOpt->ResizeToPreferred();
    m_useDirOpt = Add(std::move(useDirOpt));
    m_useDirOpt->SetValue(kControlOn);

    float extractLeft = std::max(m_useDirOpt->Frame().x1 + 4, 3 * m_margin + divider);
    m_extractPathView = pathField(extractLeft, m_useDirOpt->Frame().y0, "PrefsViewPaths:extractPathView", NULL,
                                  M_SELECT_EXTRACT_PATH, &m_extractPathBtn);

    // The favorite paths
    BStringView* favStrView = section(defaultStrView->Frame().x0,
                                      std::max(m_extractPathView->Frame().y1, m_useDirOpt->Frame().y1) + m_margin
                                      + m_vGap + 8,
                                      str(S_PREFS_PATHS_FAVOURITE));

    auto genChk = std::make_unique<BCheckBox>(gfx::Rect{3 * m_margin, 0, 3 * m_margin + 1, 1}, "PrefsViewPaths:genChk",
                                              str(S_PREFS_PATHS_GENERATE), nullptr);
    genChk->ResizeToPreferred();
    float genHeight = genChk->Frame().Height();

    const float scrollBar = 14;
    float listTop = favStrView->Frame().y1 + m_vGap + m_margin;
    float listBottom = Bounds().y1 - m_margin - scrollBar - genHeight - 6;
    auto favListView = std::make_unique<BListView>(gfx::Rect{5 * m_margin, listTop, fieldRight - scrollBar - m_margin,
                                                             std::max(listBottom, listTop + 20)},
                                                   "PrefsViewPaths:favListView", BListViewType::SingleSelection,
                                                   kFollowLeftTop,
                                                   BViewFlag::WillDraw | BViewFlag::Navigable | BViewFlag::FrameEvents);
    m_favListView = favListView.get();
    auto scrollView = std::make_unique<BScrollView>("PrefsViewPaths:scrollView", std::move(favListView),
                                                    kFollowLeftTop, BViewFlag::WillDraw | BViewFlag::FrameEvents, true,
                                                    true, BBorderStyle::Fancy);
    gfx::Rect scrollFrame = scrollView->Frame();
    Add(std::move(scrollView));

    genChk->MoveTo({genChk->Frame().x0, scrollFrame.y1 + m_vGap + 4});
    m_genChk = Add(std::move(genChk));

    // Adding and removing favorites
    auto addBtn = std::make_unique<ImageButton>(gfx::Rect{scrollFrame.x1 + m_margin, scrollFrame.y0 + 1,
                                                          scrollFrame.x1 + m_margin + 21, scrollFrame.y0 + 22},
                                                "PrefsViewPaths:addBnt", nullptr,
                                                BitmapPool::LoadAppVector("Img:PlusSign", 20, 20), nullptr,
                                                std::make_unique<BMessage>(M_ADD_CLICKED), false,
                                                ViewColor().value_or(K_BACKGROUND_COLOR), kBelowIcon, true, true, true);
    m_addBtn = Add(std::move(addBtn));
    gfx::Rect addFrame = m_addBtn->Frame();
    auto removeBtn = std::make_unique<ImageButton>(gfx::Rect{addFrame.x0, addFrame.y1 + 2 * m_margin - 3,
                                                             addFrame.x1, addFrame.y1 + 2 * m_margin - 3 + 21},
                                                   "PrefsViewPaths:removeBtn", nullptr,
                                                   BitmapPool::LoadAppVector("Img:MinusSign", 20, 20), nullptr,
                                                   std::make_unique<BMessage>(M_REMOVE_CLICKED), false,
                                                   ViewColor().value_or(K_BACKGROUND_COLOR), kBelowIcon, true, true,
                                                   true);
    m_removeBtn = Add(std::move(removeBtn));
    AddRevertButton();
}



void PrefsViewPaths::Save()
{
    (void)_prefs_paths.SetString(kPfDefOpenPath, m_openPathView->Text());
    (void)_prefs_paths.SetString(kPfDefAddPath, m_addPathView->Text());
    (void)_prefs_paths.SetString(kPfDefExtractPath, m_extractPathView->Text());
    (void)_prefs_paths.SetBool(kPfUseArkDir, m_arkDirOpt->Value() == kControlOn);

    BMessage favPathMsg('fav!');
    for (int32 i = 0; i < m_favListView->CountItems(); i++)
        (void)favPathMsg.AddString(kPath, static_cast<BStringItem*>(m_favListView->ItemAt(i))->Text());
    (void)_prefs_paths.RemoveName(kPfFavPathsMsg);
    (void)_prefs_paths.AddMessage(kPfFavPathsMsg, favPathMsg);
    (void)_prefs_paths.SetBool(kPfGenPath, IsChecked(m_genChk));
    _prefs_paths.WritePrefs();
}



void PrefsViewPaths::Load()
{
    m_openPathView->SetText(_prefs_paths.GetString(kPfDefOpenPath, ""));
    m_addPathView->SetText(_prefs_paths.GetString(kPfDefAddPath, ""));
    m_extractPathView->SetText(_prefs_paths.GetString(kPfDefExtractPath, ""));

    if (_prefs_paths.HasBool(kPfUseArkDir))
    {
        bool useArkDir = _prefs_paths.GetBool(kPfUseArkDir, false);
        if (useArkDir == true)
            m_arkDirOpt->SetValue(kControlOn);
        else
            m_useDirOpt->SetValue(kControlOn);
        ToggleExtractPathView(!useArkDir);
    }

    if (auto favPathMsg = _prefs_paths.FindMessage(kPfFavPathsMsg))
    {
        m_favListView->MakeEmpty();
        for (int32 i = 0; auto path = favPathMsg->FindString(kPath, i); i++)
            m_favListView->AddItem(std::make_unique<BStringItem>(*path));
    }

    m_genChk->SetValue(_prefs_paths.FindBoolDef(kPfGenPath, true));
}



void PrefsViewPaths::AttachedToWindow()
{
    BMessenger self(this);
    m_openPathBtn->SetTarget(self);
    m_addPathBtn->SetTarget(self);
    m_extractPathBtn->SetTarget(self);
    m_arkDirOpt->SetTarget(self);
    m_useDirOpt->SetTarget(self);
    m_addBtn->SetTarget(this);
    m_removeBtn->SetTarget(this);
    PrefsView::AttachedToWindow();
}



void PrefsViewPaths::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_SELECT_OPEN_PATH: case M_SELECT_ADD_PATH: case M_SELECT_EXTRACT_PATH: case M_ADD_CLICKED:
        {
            // NewGUI port: the system's folder dialog
            if (m_openPanel == NULL)
            {
                m_openPanel = std::make_unique<BFilePanel>(BFilePanelMode::Open, BMessenger(this), std::string_view(),
                                                           BNodeFlavor::Directory, false);
                m_openPanel->SetButtonLabel(BFilePanelButton::Default, str(S_PREFS_PATHS_SELECT));
            }

            const char* title = str(S_PREFS_PATHS_FAV_TITLE);
            if (message->what == M_SELECT_OPEN_PATH)
                title = str(S_PREFS_PATHS_OPEN_TITLE);
            else if (message->what == M_SELECT_ADD_PATH)
                title = str(S_PREFS_PATHS_ADD_TITLE);
            else if (message->what == M_SELECT_EXTRACT_PATH)
                title = str(S_PREFS_PATHS_EXTRACT_TITLE);

            auto panelMessage = std::make_unique<BMessage>(M_PATH_SELECTED);
            (void)panelMessage->AddInt32(kPathTarget, (int32)message->what);
            m_openPanel->SetMessage(std::move(panelMessage));
            m_openPanel->SetTitle(title);
            (void)m_openPanel->Show();
            break;
        }

        case M_PATH_SELECTED:
        {
            std::string path(message->GetString("paths", ""));
            if (path.empty())
                break;

            switch ((uint32)message->GetInt32(kPathTarget, 0))
            {
                case M_SELECT_OPEN_PATH: m_openPathView->SetText(path); break;
                case M_SELECT_ADD_PATH: m_addPathView->SetText(path); break;
                case M_SELECT_EXTRACT_PATH: m_extractPathView->SetText(path); break;
                case M_ADD_CLICKED:
                {
                    // check if the path is already not there in the list, only then add it
                    for (int32 i = 0; i < m_favListView->CountItems(); i++)
                    {
                        if (static_cast<BStringItem*>(m_favListView->ItemAt(i))->Text() == path)
                        {
                            BString errString = str(S_PREFS_PATHS_NOT_UNIQUE);
                            errString.ReplaceAll("%s", path.c_str());
                            auto errAlert = std::make_unique<BAlert>("error", errString.String(), str(S_OK));
                            errAlert->SetShortcut(0L, keys::kEscape);
                            (void)BAlert::Go(std::move(errAlert));
                            return;
                        }
                    }

                    int32 selIndex = m_favListView->CurrentSelection(0L);
                    if (selIndex >= 0)
                        m_favListView->AddItem(std::make_unique<BStringItem>(path), selIndex);
                    else
                        m_favListView->AddItem(std::make_unique<BStringItem>(path));
                    break;
                }
                default:
                    break;
            }
            break;
        }

        case M_USE_DIR:
        {
            ToggleExtractPathView(true);
            break;
        }

        case M_ARK_DIR:
        {
            ToggleExtractPathView(false);
            break;
        }

        case M_REMOVE_CLICKED:
        {
            int32 selIndex = m_favListView->CurrentSelection(0L);
            if (selIndex >= 0L)
            {
                (void)m_favListView->RemoveItem(selIndex);
                if (m_favListView->CountItems() - 1 >= selIndex)
                    m_favListView->Select(selIndex, false);
                else if (m_favListView->CountItems() > 0)
                    m_favListView->Select(m_favListView->CountItems() - 1, false);
            }
            break;
        }

        default:
            PrefsView::MessageReceived(message);
            break;
    }
}



void PrefsViewPaths::ToggleExtractPathView(bool enable)
{
    m_extractPathView->SetEnabled(enable);
    m_extractPathBtn->SetEnabled(enable);
}
