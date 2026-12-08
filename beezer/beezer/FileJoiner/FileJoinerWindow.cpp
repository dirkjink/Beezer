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

#include <Directory.h>
#include <Entry.h>
#include <OS.h>
#include <Path.h>

#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <algorithm>
#include <cmath>

#include <beezer/BeezerStringView.hpp>
#include <beezer/BevelView.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/FileJoiner/FileJoinerWindow.hpp>
#include <beezer/FileJoiner/Joiner.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/LocalUtils.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/RecentMgr.hpp>
#include <beezer/SelectDirPanel.hpp>
#include <libbeezer/Shared.hpp>
#include <beezer/StaticBitmapView.hpp>
#include <beezer/UIConstants.hpp>



namespace {


const uint32 M_ANSWER_FORCE_CLOSE = 'afcl';

// B_FOLLOW_LEFT_RIGHT and B_FOLLOW_RIGHT (with B_FOLLOW_TOP)
constexpr BResizingMode kFollowLeftRight = {BHorizontalFollow::LeftRight, BVerticalFollow::Top};
constexpr BResizingMode kFollowRight = {BHorizontalFollow::Right, BVerticalFollow::Top};


} // namespace



FileJoinerWindow::FileJoinerWindow(RecentMgr* dirs)
    : BWindow(gfx::Rect{10, 10, 521, 301}, str(S_FILE_JOINER_TITLE), BWindowLook::Titled, BWindowFeel::Normal,
              BWindowFlag::NotZoomable),
      m_joinInProgress(false),
      m_quitNow(false),
      m_calcGeneration(0),
      m_cancel(false),
      m_noOfPieces(0),
      m_totalSize(0),
      m_recentSplitDirs(dirs)
{
    gfx::Rect bounds = Bounds();
    auto backView = std::make_unique<BevelView>(bounds, "FileJoinerWindow:BackView", btOutset, kFollowAll,
                                                BViewFlag::WillDraw);
    m_backView = backView.get();
    m_backView->SetViewColor(K_BACKGROUND_COLOR);
    AddChild(std::move(backView));

    FontHeight fntHt;
    BFont::Plain().GetHeight(&fntHt);
    float normFontHeight = fntHt.ascent + fntHt.descent + fntHt.leading + 2.0f;
    BFont::Bold().GetHeight(&fntHt);
    float totalFontHeight = fntHt.ascent + fntHt.descent + fntHt.leading + 2.0f;
    auto add = [](BView* parent, auto view) { auto* raw = view.get(); parent->AddChild(std::move(view)); return raw; };

    // The picture and the description
    SharedBitmap joinBmp = BitmapPool::LoadAppVector("Img:FileJoiner", 32, 32);
    const float bmpSize = 32;
    add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, bmpSize + 4 * K_MARGIN, bounds.x1,
                                                          bmpSize + 4 * K_MARGIN + 2},
                                                "FileJoinerWindow:SepView1", btInset, kFollowLeftRight,
                                                BViewFlag::WillDraw));
    auto* joinBmpView = add(m_backView, std::make_unique<StaticBitmapView>(
        gfx::Rect{K_MARGIN * 5, K_MARGIN * 2, bmpSize + K_MARGIN * 5, bmpSize + K_MARGIN * 2},
        "FileJoinerWindow:splitBmpView", joinBmp));
    gfx::Rect bmpFrame = joinBmpView->Frame();
    float descriptionTop = bmpFrame.y0 + bmpFrame.Height() / 2 - normFontHeight;
    m_descStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{bmpFrame.x1 + K_MARGIN * 3, descriptionTop,
                                                                        bounds.x1 - 1, descriptionTop + totalFontHeight},
                                                              "FileJoinerWindow:DescStr", str(S_FILE_JOINER_DESC)));
    m_descStr->ResizeToPreferred();
    m_descStr2 = add(m_backView, std::make_unique<BStringView>(gfx::Rect{m_descStr->Frame().x0, m_descStr->Frame().y1 + 1,
                                                                         bounds.x1 - 1, m_descStr->Frame().y1 + 2},
                                                               "FileJoinerWindow:DescStr2", str(S_FILE_JOINER_DESC2)));
    m_descStr2->ResizeToPreferred();

    // The inner part: the first piece, the folder, the separator, the options
    float innerTop = bmpSize + 4 * K_MARGIN + 2 + K_MARGIN;
    m_innerView = add(m_backView, std::make_unique<BevelView>(gfx::Rect{K_MARGIN, innerTop, bounds.x1 - K_MARGIN,
                                                                        bounds.y1 - K_MARGIN},
                                                              "FileJoinerWindow:InnerView", btNoBevel,
                                                              kFollowLeftRight, BViewFlag::WillDraw));
    float innerWidth = m_innerView->Frame().Width();
    float pathRight = innerWidth - 2 * K_MARGIN - K_BUTTON_WIDTH;
    BString buttonText = str(S_PREFS_PATHS_SELECT);
    buttonText << "...";

    auto folderMenu = std::make_unique<BMenu>(str(S_FOLDER_FOR_JOINED_FILE));
    m_folderMenu = folderMenu.get();
    float divider = K_MARGIN + m_innerView->StringWidth(str(S_FOLDER_FOR_JOINED_FILE)) + 36;
    for (const char* text : {str(S_FIRST_FILE_TO_JOIN), str(S_SPLIT_SEPARATOR), str(S_NUMBER_OF_PIECES)})
        divider = std::max(divider, K_MARGIN + m_innerView->StringWidth(text) + 8);

    m_filePathView = add(m_innerView, std::make_unique<BTextControl>(gfx::Rect{K_MARGIN, K_MARGIN, pathRight,
                                                                               K_MARGIN + 1},
                                                                     "FileJoinerWindow:FilePathView",
                                                                     str(S_FIRST_FILE_TO_JOIN), "", nullptr,
                                                                     kFollowLeftRight));
    m_filePathView->SetDivider(divider);
    m_filePathView->SetModificationMessage(std::make_unique<BMessage>(M_UPDATE_DATA));
    gfx::Rect fileFrame = m_filePathView->Frame();
    m_selectFileBtn = add(m_innerView, std::make_unique<BButton>(
        gfx::Rect{innerWidth - K_MARGIN - K_BUTTON_WIDTH, fileFrame.y0 - 4, innerWidth - K_MARGIN,
                  fileFrame.y0 - 4 + K_BUTTON_HEIGHT},
        "FileJoinerWindow:SelectFileBtn", buttonText.String(), std::make_unique<BMessage>(M_SELECT_JOIN_FILE),
        kFollowRight));

    float folderTop = fileFrame.y1 + K_MARGIN;
    m_folderField = add(m_innerView, std::make_unique<BMenuField>(gfx::Rect{K_MARGIN, folderTop, divider,
                                                                            folderTop + 1},
                                                                  "FileJoinerWindow:FolderField", "",
                                                                  std::move(folderMenu)));
    m_folderField->SetDivider(0);
    m_folderField->ResizeToPreferred();
    m_folderPathView = add(m_innerView, std::make_unique<BTextControl>(
        gfx::Rect{K_MARGIN + divider + 1, folderTop + 2, pathRight, folderTop + 3}, "FileJoinerWindow:FolderPathView",
        "", "", nullptr, kFollowLeftRight));
    m_folderPathView->SetDivider(0);
    m_folderPathView->SetModificationMessage(std::make_unique<BMessage>(M_UPDATE_DATA));
    gfx::Rect folderFrame = m_folderPathView->Frame();
    m_selectFolderBtn = add(m_innerView, std::make_unique<BButton>(
        gfx::Rect{innerWidth - K_MARGIN - K_BUTTON_WIDTH, folderFrame.y0 - 4, innerWidth - K_MARGIN,
                  folderFrame.y0 - 4 + K_BUTTON_HEIGHT},
        "FileJoinerWindow:SelectFolderBtn", buttonText.String(), std::make_unique<BMessage>(M_SELECT_JOIN_FOLDER),
        kFollowRight));

    float sepTop = std::max(folderFrame.y1, m_folderField->Frame().y1) + K_MARGIN + 2;
    m_separatorView = add(m_innerView, std::make_unique<BTextControl>(gfx::Rect{K_MARGIN, sepTop,
                                                                                K_MARGIN + divider + 50, sepTop + 1},
                                                                      "FileJoinerWindow:SeparatorView",
                                                                      str(S_SPLIT_SEPARATOR), "_", nullptr));
    m_separatorView->SetDivider(divider + 1);
    m_separatorView->TextView()->SetMaxBytes(128);
    for (char character : {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', '/', '\\', '*', '?'})
        m_separatorView->TextView()->DisallowChar(character);
    m_separatorView->SetModificationMessage(std::make_unique<BMessage>(M_SEPARATOR_CHANGED));

    // The options, right of a line
    gfx::Rect sepFrame = m_separatorView->Frame();
    float lineLeft = sepFrame.x1 + 4 * K_MARGIN + 2;
    auto* sepView2 = add(m_innerView, std::make_unique<BevelView>(gfx::Rect{lineLeft, sepFrame.y0 - 2, lineLeft + 2,
                                                                            sepFrame.y0 - 1},
                                                                  "FileJoinerWindow:sepView2", btInset,
                                                                  kFollowLeftTop, BViewFlag::WillDraw));
    float top = sepFrame.y0;
    auto checkBox = [&](const char* name, const char* label, bool on)
    {
        auto box = std::make_unique<BCheckBox>(gfx::Rect{lineLeft + 3 * K_MARGIN, top, lineLeft + 3 * K_MARGIN + 1,
                                                         top + 1},
                                               name, label, nullptr);
        box->ResizeToPreferred();
        box->SetValue(on ? kControlOn : kControlOff);
        top = box->Frame().y1 + 1;
        return add(m_innerView, std::move(box));
    };
    m_openChk = checkBox("FileJoinerwindow:OpenChk", str(S_OPEN_DIR_AFTER_JOIN), true);
    m_closeChk = checkBox("FileJoinerWindow:CloseChk", str(S_CLOSE_AFTER_JOIN), true);
    m_deleteChk = checkBox("FileJoinerWindow:DeleteChk", str(S_DELETE_AFTER_JOIN), false);
    sepView2->ResizeTo(2, m_deleteChk->Frame().y1 + 2 - sepView2->Frame().y0);
    m_innerView->ResizeTo(innerWidth, m_deleteChk->Frame().y1 + K_MARGIN);
    float innerBottom = m_innerView->Frame().y1;

    // The number of pieces and the size of the joined file
    add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, innerBottom + K_MARGIN + 1, bounds.x1,
                                                          innerBottom + K_MARGIN + 3},
                                                "FileJoinerWindow:SepView3", btInset, kFollowLeftRight,
                                                BViewFlag::WillDraw));
    float infoTop = innerBottom + 3 * K_MARGIN + 3;
    auto* noPiecesStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{2 * K_MARGIN, infoTop, 2 * K_MARGIN + 1,
                                                                                infoTop + 1},
                                                                      "FileJoinerWindow:noPiecesStr",
                                                                      str(S_NUMBER_OF_PIECES)));
    noPiecesStr->ResizeToPreferred();
    float valueLeft = m_innerView->Frame().x0 + divider + 1 + K_MARGIN;
    m_piecesStr = add(m_backView, std::make_unique<BeezerStringView>(
        gfx::Rect{valueLeft - 3, noPiecesStr->Frame().y0, valueLeft + 120, noPiecesStr->Frame().y1 + 1},
        "FileJoinerWindow:PiecesStr", "-"));
    m_piecesStr->SetViewColor(K_BACKGROUND_COLOR);
    float sizeTop = noPiecesStr->Frame().y1 + K_MARGIN - 1;
    auto* sizeStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{noPiecesStr->Frame().x0, sizeTop,
                                                                            noPiecesStr->Frame().x0 + 1, sizeTop + 1},
                                                                  "FileJoinerWindow:SizeLabel", str(S_JOINT_FILE_SIZE)));
    sizeStr->ResizeToPreferred();
    m_sizeStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{valueLeft, sizeStr->Frame().y0, valueLeft + 160,
                                                                        sizeStr->Frame().y1},
                                                              "FileJoinerWindow:SizeStr", "-"));

    float buttonTop = noPiecesStr->Frame().y0 + K_MARGIN;
    m_refreshBtn = add(m_backView, std::make_unique<BButton>(
        gfx::Rect{valueLeft + 170, buttonTop, valueLeft + 170 + K_BUTTON_WIDTH + K_MARGIN, buttonTop + K_BUTTON_HEIGHT},
        "FileJoinerWindow:RefreshBtn", str(S_REFRESH_INFO), std::make_unique<BMessage>(M_REFRESH_INFO)));
    m_refreshBtn->SetEnabled(false);
    m_joinBtn = add(m_backView, std::make_unique<BButton>(
        gfx::Rect{bounds.x1 - 2 * K_MARGIN - K_BUTTON_WIDTH - 3, buttonTop, bounds.x1 - 2 * K_MARGIN - 3,
                  buttonTop + K_BUTTON_HEIGHT},
        "FileJoinerWindow:JoinBtn", str(S_JOIN), std::make_unique<BMessage>(M_JOIN_NOW), kFollowRight));
    SetDefaultButton(m_joinBtn);
    m_joinBtn->SetEnabled(false);

    float lineTop = std::max(m_sizeStr->Frame().y1, m_joinBtn->Frame().y1) + K_MARGIN;
    add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, lineTop, bounds.x1, lineTop + 2},
                                                "FileJoinerWindow:SepView4", btInset, kFollowLeftRight,
                                                BViewFlag::WillDraw));
    float statusTop = lineTop + 2 * K_MARGIN + 3;
    m_statusBar = add(m_backView, std::make_unique<BStatusBar>(gfx::Rect{3 * K_MARGIN, statusTop,
                                                                         bounds.x1 - 3 * K_MARGIN, statusTop + 1},
                                                               "FileJoinerWindow:StatusBar"));
    m_statusBar->ResizeToPreferred();
    m_statusBar->SetResizingMode(kFollowLeftRight);
    m_statusBar->ResizeTo(bounds.x1 - 6 * K_MARGIN, m_statusBar->Frame().Height());
    m_statusBar->SetBarHeight(K_PROGRESSBAR_HEIGHT);
    m_statusBar->SetBarColor(K_PROGRESS_COLOR);

    m_hideProgress = lineTop + K_MARGIN;
    m_showProgress = m_statusBar->Frame().y1 + K_MARGIN;

    // Calculate minimum width of window dynamically
    float maxWidth = std::max({m_innerView->Frame().x0 + m_openChk->Frame().x1,
                               m_innerView->Frame().x0 + m_deleteChk->Frame().x1, m_descStr2->Frame().x1,
                               m_descStr->Frame().x1});
    maxWidth += 2 * K_MARGIN;
    m_minWidth = std::max(maxWidth, 520.0f);
    ToggleWindowHeight(false);
    if (Frame().Width() < m_minWidth)
        ResizeTo(m_minWidth, Frame().Height());

    // Center window on-screen
    CenterOnScreen();

    // Set focus control
    m_filePathView->MakeFocus(true);
    UpdateRecentMenus();
}



FileJoinerWindow::~FileJoinerWindow()
{
    // NewGUI port: the application hears of it here (Haiku's Quit() told it)
    (void)AppMessenger().SendMessage(M_CLOSE_FILE_JOINER);
}



bool FileJoinerWindow::QuitRequested()
{
    // NewGUI port: the question does not wait; the window closes when the join is done (or canceled)
    if (m_joinInProgress)
    {
        if (m_quitNow == false)
        {
            auto alert = std::make_unique<BAlert>("Quit", str(S_FORCE_JOIN_CLOSE_WARNING), str(S_DONT_FORCE_CLOSE),
                                                  str(S_FORCE_CLOSE), "", BButtonWidth::AsUsual,
                                                  BAlertType::Warning);
            alert->SetShortcut(0L, keys::kEscape);
            (void)BAlert::Go(std::move(alert), std::make_unique<BInvoker>(
                std::make_unique<BMessage>(M_ANSWER_FORCE_CLOSE), BMessenger(this)));
            m_quitNow = true;
        }
        return false;
    }

    // a calculation still running only answers a window that is gone
    m_cancel = true;
    return BWindow::QuitRequested();
}



void FileJoinerWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_JOIN_NOW:
        {
            if (m_joinInProgress == false)
            {
                UpdateData();
                ToggleWindowHeight(true);
                m_cancel = false;
                BMessage* data = new BMessage('join');
                (void)data->AddString("chunk", m_chunkPathStr.String());
                (void)data->AddString("folder", m_dirPathStr.String());
                (void)data->AddString("separator", m_separatorStr.String());
                (void)data->AddPointer("cancel", (const void*)&m_cancel);
                (void)data->AddMessenger("window", BMessenger(this));
                thread_id thread = spawn_thread(_joiner, "_joiner", B_NORMAL_PRIORITY, (void*)data);
                if (thread < 0)
                {
                    delete data;
                    break;
                }
                resume_thread(thread);
                m_joinBtn->SetLabel(str(S_CANCEL));
                m_joinInProgress = true;
                SetDefaultButton(nullptr);
            }
            else
            {
                m_cancel = true;
                m_joinBtn->SetEnabled(false);
            }
            break;
        }

        case M_ANSWER_FORCE_CLOSE:
        {
            if (message->GetInt32("which", 0) == 1L && m_joinInProgress)
            {
                m_cancel = true;
                m_joinBtn->SetEnabled(false);
            }
            else if (m_joinInProgress == false)
                (void)PostMessage(kQuitRequested);
            break;
        }

        case M_SELECT_JOIN_FILE:
        {
            if (m_filePanel == NULL)
            {
                m_filePanel = std::make_unique<BFilePanel>(BFilePanelMode::Open, BMessenger(this), std::string_view(),
                                                           BNodeFlavor::File, false,
                                                           std::make_unique<BMessage>(M_JOIN_FILE_SELECTED));
                m_filePanel->SetTitle(str(S_JOIN_FILE_SELECT_TITLE));
            }
            (void)m_filePanel->Show();
            break;
        }

        case M_JOIN_FILE_SELECTED: case kSimpleData:
        {
            // Also handle drag 'n drop (NewGUI: the paths in "paths")
            BEntry entry(std::string(message->GetString("paths", "")).c_str(), true);
            BPath filePath;
            if (entry.GetPath(&filePath) != B_OK)
                break;
            m_filePathView->SetText(filePath.Path());
            filePath.GetParent(&filePath);
            m_folderPathView->SetText(filePath.Path());
            UpdateData();
            RefreshInfo();
            break;
        }

        case M_SELECT_JOIN_FOLDER:
        {
            if (m_dirPanel == NULL)
            {
                m_dirPanel = std::make_unique<SelectDirPanel>(BMessenger(this), std::string_view(),
                                                              std::make_unique<BMessage>(M_JOIN_FOLDER_SELECTED));
                m_dirPanel->SetButtonLabel(BFilePanelButton::Default, str(S_SPLIT_FOLDER_SELECT));
                m_dirPanel->SetTitle(str(S_JOIN_FOLDER_SELECT_TITLE));
            }
            (void)m_dirPanel->Show();
            break;
        }

        case M_JOIN_FOLDER_SELECTED:
        {
            std::string path(message->GetString("paths", ""));
            if (path.empty())
                break;
            m_folderPathView->SetText(path);
            UpdateData();
            // No need to call refresh info when output file folder is selected
            break;
        }

        case M_RECENT_SPLIT_DIR:
        {
            m_folderPathView->SetText(message->GetString(kRecentSplitDir, ""));
            UpdateData();
            break;
        }

        case M_UPDATE_DATA:
        {
            UpdateData();
            break;
        }

        case M_REFRESH_INFO:
        {
            RefreshInfo();
            break;
        }

        case M_CALC_COMPLETE:
        {
            // only the last calculation counts
            if (message->GetInt32("generation", -1) != m_calcGeneration)
                break;

            m_noOfPieces = message->GetInt32(kCount, 0);
            m_totalSize = message->GetInt64(kSize, 0);
            m_sizeStr->SetText(LocaleStringFromBytes(m_totalSize).String());
            BString countStr;
            countStr << m_noOfPieces;
            m_piecesStr->SetText(countStr.String());
            UpdateData();
            break;
        }

        case M_SEPARATOR_CHANGED:
        {
            m_separatorStr = std::string(m_separatorView->Text()).c_str();
            if (m_separatorStr.Length() > 0)
                RefreshInfo();
            break;
        }

        case BZR_UPDATE_PROGRESS:
        {
            float delta = message->GetFloat("delta", 0);
            int percent = (int)std::ceil(100 * ((m_statusBar->CurrentValue() + delta) / m_statusBar->MaxValue()));
            BString percentStr;
            percentStr << percent << "%";
            BString text = str(S_JOINING_FILE);
            text << " " << std::string(message->GetString("text", "")).c_str();
            m_statusBar->Update(delta, std::string_view(text.String()), std::string_view(percentStr.String()));
            (void)message->SendReply(BMessage('DUMB'));
            break;
        }

        case M_OPERATION_COMPLETE:
        {
            m_joinInProgress = false;
            m_joinBtn->SetEnabled(true);
            SetDefaultButton(m_joinBtn);
            status_t result = message->GetInt32(kResult, BZR_ERROR);
            ToggleWindowHeight(false);
            m_statusBar->Reset();

            std::unique_ptr<BAlert> alert;
            if (result == BZR_DONE)
            {
                alert = std::make_unique<BAlert>("Done", str(S_JOIN_SUCCESS), str(S_OK), "", "",
                                                 BButtonWidth::AsUsual, BAlertType::Info);
            }
            else if (result == BZR_CANCEL)
            {
                alert = std::make_unique<BAlert>("Cancel", str(S_JOIN_CANCEL), str(S_OK), "", "",
                                                 BButtonWidth::AsUsual, BAlertType::Warning);
            }
            else
            {
                alert = std::make_unique<BAlert>("Error", str(S_JOIN_ERROR), str(S_OK), "", "",
                                                 BButtonWidth::AsUsual, BAlertType::Stop);
            }

            // In case of no-errors with input files and output dirs, save them to recent lists
            if (result == BZR_DONE || result == BZR_CANCEL)
            {
                m_recentSplitDirs->AddPath(m_dirPathStr.String());
                UpdateRecentMenus();
            }

            // Find and delete source files if needed and only if the join operation was successful!
            if (result == BZR_DONE && m_deleteChk->Value() == kControlOn)
                DeleteChunks(m_chunkPathStr.String(), m_separatorStr.String());

            // Disable buttons as needed, etc. after pieces are deleted etc it will be disabled
            // or else enabled
            RefreshInfo();
            UpdateData();
            m_joinBtn->SetLabel(str(S_JOIN));
            alert->SetShortcut(0L, keys::kEscape);
            (void)BAlert::Go(std::move(alert));

            if (m_openChk->Value() == kControlOn)
                OpenFolder(m_dirPathStr.String());

            if (m_quitNow || (result == BZR_DONE && m_closeChk->Value() == kControlOn))
                (void)PostMessage(kQuitRequested);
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



void FileJoinerWindow::UpdateRecentMenus()
{
    m_recentSplitDirs->UpdateMenu(m_folderMenu, kRecentSplitDir, BMessenger());
}



void FileJoinerWindow::UpdateData()
{
    std::string sourcePath(m_filePathView->Text());
    std::string folderPath(m_folderPathView->Text());
    BEntry sourceEntry(sourcePath.c_str(), true);
    m_separatorView->SetEnabled(sourceEntry.IsFile());
    BEntry outputDir(folderPath.c_str(), false);
    m_chunkPathStr = sourcePath.c_str();
    m_separatorStr = std::string(m_separatorView->Text()).c_str();
    m_dirPathStr = folderPath.c_str();
    m_statusBar->SetMaxValue((float)m_totalSize);
    m_refreshBtn->SetEnabled(sourceEntry.Exists());
    m_joinBtn->SetEnabled(m_joinInProgress
                          || (outputDir.Exists() && sourceEntry.Exists() && m_noOfPieces > 1));
}



void FileJoinerWindow::RefreshInfo()
{
    // NewGUI port: a new calculation replaces one still running, whose answer is ignored (Haiku's
    // version canceled it and waited on the window's thread, and passed the cancel flag wrongly)
    m_calcGeneration++;
    BMessage* msg = new BMessage('calc');
    (void)msg->AddString(kPath, std::string(m_filePathView->Text()));
    (void)msg->AddString("separator", std::string(m_separatorView->Text()));
    (void)msg->AddInt32("generation", m_calcGeneration);
    (void)msg->AddMessenger("window", BMessenger(this));
    thread_id thread = spawn_thread(_calcsize, "_calcsize", B_NORMAL_PRIORITY, (void*)msg);
    if (thread < 0)
    {
        delete msg;
        return;
    }
    resume_thread(thread);
}



void FileJoinerWindow::DeleteChunks(const char* firstChunkPathStr, const char* separator)
{
    for (const std::string& path : ChunkPaths(firstChunkPathStr, separator))
        BEntry(path.c_str()).Remove();
}



void FileJoinerWindow::ToggleWindowHeight(bool expand)
{
    // NewGUI port: at once (Haiku's version animated it); the height is fixed by the size limits
    float height = expand ? m_showProgress : m_hideProgress;
    SetSizeLimits(m_minWidth, kSizeUnlimited, height, height);
    ResizeTo(Frame().Width(), height);
}



int32 FileJoinerWindow::_calcsize(void* arg)
{
    // Thread that computes the number and total size of the pieces of the chosen first piece, or of
    // the files of a chosen folder
    std::unique_ptr<BMessage> msg(static_cast<BMessage*>(arg));
    BMessenger window = msg->GetMessenger("window", BMessenger());
    int32 fileCount = 0;
    off_t totalSize = 0;

    BEntry entry(std::string(msg->GetString(kPath, "")).c_str(), true);
    if (entry.IsDirectory())
    {
        BDirectory dir(&entry);
        BEntry child;
        while (dir.GetNextEntry(&child, false) == B_OK)
        {
            if (child.IsFile())
            {
                off_t size = 0;
                child.GetSize(&size);
                fileCount++;
                totalSize += size;
            }
        }
    }
    else
    {
        BPath path;
        entry.GetPath(&path);
        if (path.Path() != NULL)
        {
            FindChunks(path.Path(), std::string(msg->GetString("separator", "_")).c_str(), fileCount, totalSize,
                       NULL);
        }
        if (fileCount == 0 && entry.Exists())
        {
            fileCount = 1;
            entry.GetSize(&totalSize);
        }
    }

    BMessage reply(M_CALC_COMPLETE);
    (void)reply.AddInt32(kCount, fileCount);
    (void)reply.AddInt64(kSize, totalSize);
    (void)reply.AddInt32("generation", msg->GetInt32("generation", 0));
    (void)window.SendMessage(reply);
    return 0;
}



int32 FileJoinerWindow::_joiner(void* arg)
{
    // The thread that does controls the join process
    std::unique_ptr<BMessage> data(static_cast<BMessage*>(arg));
    BMessenger window = data->GetMessenger("window", BMessenger());
    volatile bool* cancel = static_cast<volatile bool*>(const_cast<void*>(data->GetPointer("cancel", NULL)));
    status_t result = JoinFile(std::string(data->GetString("chunk", "")).c_str(),
                               std::string(data->GetString("folder", "")).c_str(),
                               std::string(data->GetString("separator", "_")).c_str(), &window, cancel);

    BMessage completeMsg(M_OPERATION_COMPLETE);
    (void)completeMsg.AddInt32(kResult, result);
    (void)window.SendMessage(completeMsg);
    return result;
}
