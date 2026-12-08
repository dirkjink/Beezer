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

#include <File.h>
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
#include <libngui/LayoutUtils.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <sys/stat.h>

#include <algorithm>
#include <cmath>

#include <beezer/BeezerStringView.hpp>
#include <beezer/BevelView.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/FSUtils/FSUtils.hpp>
#include <beezer/FileSplitter/FileSplitterWindow.hpp>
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


// The digits and the characters that cannot be in a separator
void DisallowSeparatorChars(BTextView* textView)
{
    for (char character : {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', '/', '\\', '*', '?'})
        textView->DisallowChar(character);
}


} // namespace



FileSplitterWindow::FileSplitterWindow(RecentMgr* files, RecentMgr* dirs)
    : BWindow(gfx::Rect{10, 10, 541, 351}, str(S_FILE_SPLITTER_TITLE), BWindowLook::Titled, BWindowFeel::Normal,
              BWindowFlag::NotZoomable),
      m_fragmentSize(0),
      m_fragmentCount(0),
      m_sepString("_"),
      m_cancel(false),
      m_splitInProgress(false),
      m_quitNow(false),
      m_recentSplitFiles(files),
      m_recentSplitDirs(dirs)
{
    gfx::Rect bounds = Bounds();
    auto backView = std::make_unique<BevelView>(bounds, "FileSplitterWindow:BackView", btOutset, kFollowAll,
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
    SharedBitmap splitBmp = BitmapPool::LoadAppVector("Img:FileSplitter", 32, 32);
    const float bmpSize = 32;
    add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, bmpSize + 4 * K_MARGIN, bounds.x1,
                                                          bmpSize + 4 * K_MARGIN + 2},
                                                "FileSplitterWindow:SepView1", btInset, kFollowLeftRight,
                                                BViewFlag::WillDraw));
    auto* splitBmpView = add(m_backView, std::make_unique<StaticBitmapView>(
        gfx::Rect{K_MARGIN * 5, K_MARGIN * 2, bmpSize + K_MARGIN * 5, bmpSize + K_MARGIN * 2},
        "FileSplitterWindow:splitBmpView", splitBmp));
    gfx::Rect bmpFrame = splitBmpView->Frame();
    float descriptionTop = bmpFrame.y0 + bmpFrame.Height() / 2 - normFontHeight;
    m_descStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{bmpFrame.x1 + K_MARGIN * 3, descriptionTop,
                                                                        bounds.x1 - 1, descriptionTop + totalFontHeight},
                                                              "FileSplitterWindow:DescStr", str(S_FILE_SPLITTER_DESC)));
    m_descStr->ResizeToPreferred();
    m_descStr2 = add(m_backView, std::make_unique<BStringView>(gfx::Rect{m_descStr->Frame().x0, m_descStr->Frame().y1 + 1,
                                                                         bounds.x1 - 1, m_descStr->Frame().y1 + 2},
                                                               "FileSplitterWindow:DescStr2",
                                                               str(S_FILE_SPLITTER_DESC2)));
    m_descStr2->ResizeToPreferred();

    // The inner part: what to split, where to, how
    float innerTop = bmpSize + 4 * K_MARGIN + 2 + K_MARGIN;
    m_innerView = add(m_backView, std::make_unique<BevelView>(gfx::Rect{K_MARGIN, innerTop, bounds.x1 - K_MARGIN,
                                                                        bounds.y1 - K_MARGIN},
                                                              "FileSplitterWindow:InnerView", btNoBevel,
                                                              kFollowLeftRight, BViewFlag::WillDraw));
    float innerWidth = m_innerView->Frame().Width();

    auto fileMenu = std::make_unique<BMenu>(str(S_FILE_TO_SPLIT));
    m_fileMenu = fileMenu.get();
    m_fileField = add(m_innerView, std::make_unique<BMenuField>(
        gfx::Rect{K_MARGIN, K_MARGIN, K_MARGIN + m_backView->StringWidth(str(S_FILE_TO_SPLIT)) + 40, K_MARGIN + 1},
        "FileSplitterWindow:FileField", "", std::move(fileMenu)));
    m_fileField->SetDivider(0);
    m_fileField->ResizeToPreferred();

    auto folderMenu = std::make_unique<BMenu>(str(S_FOLDER_FOR_PIECES));
    m_folderMenu = folderMenu.get();
    float folderTop = m_fileField->Frame().y1 + K_MARGIN - 1;
    m_folderField = add(m_innerView, std::make_unique<BMenuField>(
        gfx::Rect{K_MARGIN, folderTop, K_MARGIN + m_backView->StringWidth(str(S_FOLDER_FOR_PIECES)) + 40,
                  folderTop + 1},
        "FileSplitterWindow:FolderField", "", std::move(folderMenu)));
    m_folderField->SetDivider(0);
    m_folderField->ResizeToPreferred();

    float maxWidth = std::max(m_folderField->Frame().Width(), m_fileField->Frame().Width());
    for (const char* text : {str(S_SIZE_OF_PIECES), str(S_CUSTOM_SIZE_PROMPT), str(S_NUMBER_OF_PIECES),
                             str(S_SPLIT_FILE_SIZE), str(S_SPLIT_SEPARATOR)})
    {
        maxWidth = std::max(maxWidth, m_backView->StringWidth(text));
    }
    maxWidth += 2 * K_MARGIN;

    // The paths with their "Select..." buttons
    BString buttonText = str(S_PREFS_PATHS_SELECT);
    buttonText << "...";
    float pathRight = innerWidth - 2 * K_MARGIN - K_BUTTON_WIDTH;
    auto pathField = [&](BMenuField* field, const char* name, uint32 command, BButton** button)
    {
        float top = field->Frame().y0 + 2;
        auto control = std::make_unique<BTextControl>(gfx::Rect{maxWidth, top, pathRight, top + 1}, name, "", "",
                                                      nullptr, kFollowLeftRight);
        control->SetDivider(0);
        control->SetModificationMessage(std::make_unique<BMessage>(M_UPDATE_DATA));
        BTextControl* added = add(m_innerView, std::move(control));
        gfx::Rect frame = added->Frame();
        *button = add(m_innerView, std::make_unique<BButton>(gfx::Rect{frame.x1 + K_MARGIN, frame.y0 - 4,
                                                                       frame.x1 + K_MARGIN + K_BUTTON_WIDTH,
                                                                       frame.y0 - 4 + K_BUTTON_HEIGHT},
                                                             std::string(name) + "Btn", buttonText.String(),
                                                             std::make_unique<BMessage>(command), kFollowRight));
        return added;
    };
    m_filePathView = pathField(m_fileField, "FileSplitterView:FilePathView", M_SELECT_SPLIT_FILE, &m_selectFileBtn);
    m_folderPathView = pathField(m_folderField, "FileSplitterView:FolderPathView", M_SELECT_SPLIT_FOLDER,
                                 &m_selectFolderBtn);

    // The size of the pieces: predefined or custom
    auto sizePopUp = std::make_unique<BPopUpMenu>("Sizes", true, true);
    m_sizePopUp = sizePopUp.get();
    m_sizePopUp->AddItem(std::make_unique<BMenuItem>(str(S_CUSTOM_SIZE), std::make_unique<BMessage>(M_CUSTOM_SIZE)));
    m_sizePopUp->AddSeparatorItem();
    for (const char* label : {str(S_144_MB_FLOPPY), str(S_120_MB_FLOPPY), str(S_100_MB_ZIP), str(S_250_MB_ZIP),
                              str(S_650_MB_CD), str(S_700_MB_CD), str(S_800_MB_CD), str(S_1_GB_JAZ),
                              str(S_2_GB_JAZ)})
    {
        m_sizePopUp->AddItem(std::make_unique<BMenuItem>(label, std::make_unique<BMessage>(M_PREDEFINED_SIZE)));
    }
    m_sizePopUp->ItemAt(0L)->SetMarked(true);
    float sizeTop = std::max(m_folderField->Frame().y1, m_folderPathView->Frame().y1) + K_MARGIN - 1;
    m_sizeField = add(m_innerView, std::make_unique<BMenuField>(gfx::Rect{K_MARGIN, sizeTop, innerWidth - K_MARGIN,
                                                                          sizeTop + 1},
                                                                "FileSplitterWindow:SizeField", str(S_SIZE_OF_PIECES),
                                                                std::move(sizePopUp)));
    m_sizeField->SetDivider(maxWidth - K_MARGIN - 1);
    m_sizeField->ResizeToPreferred();
    m_sizeField->ResizeTo(innerWidth - 2 * K_MARGIN, m_sizeField->Frame().Height());

    float customTop = m_sizeField->Frame().y1 + K_MARGIN - 1;
    m_customSizeView = add(m_innerView, std::make_unique<BTextControl>(gfx::Rect{K_MARGIN, customTop,
                                                                                 maxWidth + 90, customTop + 1},
                                                                       "FileSplitterWindow:CustomSizeView",
                                                                       str(S_CUSTOM_SIZE_PROMPT), "", nullptr));
    m_customSizeView->SetDivider(maxWidth - K_MARGIN - 3);
    m_customSizeView->SetModificationMessage(std::make_unique<BMessage>(M_UPDATE_DATA));

    // !! IMPORTANT !! Order is very critical, if the order below changes, the change must also be reflected
    // in "UpdateData()" function
    auto prefixPopUp = std::make_unique<BPopUpMenu>("SizePrefix", true, true);
    m_prefixPopUp = prefixPopUp.get();
    for (const char* label : {str(S_PREFIX_BYTES), str(S_PREFIX_KB), str(S_PREFIX_MB), str(S_PREFIX_GB)})
        m_prefixPopUp->AddItem(std::make_unique<BMenuItem>(label, std::make_unique<BMessage>(M_UPDATE_DATA)));
    m_prefixPopUp->ItemAt(2L)->SetMarked(true);
    gfx::Rect customFrame = m_customSizeView->Frame();
    m_prefixField = add(m_innerView, std::make_unique<BMenuField>(gfx::Rect{customFrame.x1 + K_MARGIN, customFrame.y0 - 2,
                                                                            customFrame.x1 + K_MARGIN + 80,
                                                                            customFrame.y0 - 1},
                                                                  "FileSplitterWindow:PrefixView", "",
                                                                  std::move(prefixPopUp)));
    m_prefixField->SetDivider(0);
    m_prefixField->ResizeToPreferred();

    float sepTop = m_prefixField->Frame().y1 + K_MARGIN;
    m_separatorView = add(m_innerView, std::make_unique<BTextControl>(gfx::Rect{K_MARGIN, sepTop, customFrame.x1,
                                                                                sepTop + 1},
                                                                      "FileSplitter:SeparatorView",
                                                                      str(S_SPLIT_SEPARATOR), "_", nullptr));
    m_separatorView->SetDivider(m_customSizeView->Divider());
    m_separatorView->TextView()->SetMaxBytes(128);
    DisallowSeparatorChars(m_separatorView->TextView());
    m_separatorView->SetModificationMessage(std::make_unique<BMessage>(M_SEPARATOR_CHANGED));

    // The options, right of a line
    float lineLeft = std::max(m_prefixField->Frame().x1, m_separatorView->Frame().x1) + 3 * K_MARGIN;
    add(m_innerView, std::make_unique<BevelView>(gfx::Rect{lineLeft, customFrame.y0 - 2, lineLeft + 2,
                                                           m_separatorView->Frame().y1},
                                                 "FileSplitterWindow:sepView4", btInset, kFollowLeftTop,
                                                 BViewFlag::WillDraw));
    float top = customFrame.y0 - 2;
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
    m_openDirChk = checkBox("FileSplitterWindow:OpenDirChk", str(S_OPEN_DIR_AFTER_SPLIT), true);
    m_closeChk = checkBox("FileSplitterWindow:CloseChk", str(S_CLOSE_AFTER_SPLIT), true);
    m_createChk = checkBox("FileSplitterWindow:CreateChk", str(S_CREATE_EXE), false);

    float innerBottom = std::max(m_separatorView->Frame().y1, m_createChk->Frame().y1) + K_MARGIN;
    m_innerView->ResizeTo(innerWidth, innerBottom);
    innerBottom = m_innerView->Frame().y1;

    // The number and size of the pieces
    add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, innerBottom + K_MARGIN + 1, bounds.x1,
                                                          innerBottom + K_MARGIN + 3},
                                                "FileSplitterWindow:SepView2", btInset, kFollowLeftRight,
                                                BViewFlag::WillDraw));
    float infoTop = innerBottom + 3 * K_MARGIN + 3;
    auto* noPiecesStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{2 * K_MARGIN, infoTop, 2 * K_MARGIN + 1,
                                                                                infoTop + 1},
                                                                      "FileSplitterWindow:noPiecesStr",
                                                                      str(S_NUMBER_OF_PIECES)));
    noPiecesStr->ResizeToPreferred();
    float valueLeft = m_innerView->Frame().x0 + maxWidth + K_MARGIN;
    m_piecesStr = add(m_backView, std::make_unique<BeezerStringView>(
        gfx::Rect{valueLeft - 3, noPiecesStr->Frame().y0, bounds.x1 - K_MARGIN, noPiecesStr->Frame().y1 + 1},
        "FileSplitterWindow:PiecesStr", "-"));
    m_piecesStr->SetViewColor(K_BACKGROUND_COLOR);

    float sizeInfoTop = noPiecesStr->Frame().y1 + K_MARGIN - 1;
    auto* sizeStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{noPiecesStr->Frame().x0, sizeInfoTop,
                                                                            noPiecesStr->Frame().x0 + 1, sizeInfoTop + 1},
                                                                  "FileSplitterWindow:sizeStr", str(S_SPLIT_FILE_SIZE)));
    sizeStr->ResizeToPreferred();
    m_sizeStr = add(m_backView, std::make_unique<BStringView>(gfx::Rect{valueLeft, sizeStr->Frame().y0,
                                                                        bounds.x1 - K_MARGIN, sizeStr->Frame().y1},
                                                              "FileSplitterWindow:SizeStr", "-", kFollowLeftRight));

    // The split button and the progress below
    float lineTop = m_sizeStr->Frame().y1 + K_MARGIN;
    m_splitBtn = add(m_backView, std::make_unique<BButton>(
        gfx::Rect{bounds.x1 - 2 * K_MARGIN - K_BUTTON_WIDTH - 3, lineTop - K_MARGIN - 6 - K_BUTTON_HEIGHT,
                  bounds.x1 - 2 * K_MARGIN - 3, lineTop - K_MARGIN - 6},
        "FileSplitterWindow:SplitBtn", str(S_SPLIT), std::make_unique<BMessage>(M_SPLIT_NOW), kFollowRight));
    SetDefaultButton(m_splitBtn);
    m_splitBtn->SetEnabled(false);

    add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, lineTop, bounds.x1, lineTop + 2},
                                                "FileSplitterWindow:SepView3", btInset, kFollowLeftRight,
                                                BViewFlag::WillDraw));
    float statusTop = lineTop + 2 * K_MARGIN + 3;
    m_statusBar = add(m_backView, std::make_unique<BStatusBar>(gfx::Rect{3 * K_MARGIN, statusTop,
                                                                         bounds.x1 - 3 * K_MARGIN, statusTop + 1},
                                                               "FileSplitterWindow:StatusBar"));
    m_statusBar->ResizeToPreferred();
    m_statusBar->SetResizingMode(kFollowLeftRight);
    m_statusBar->ResizeTo(bounds.x1 - 6 * K_MARGIN, m_statusBar->Frame().Height());
    m_statusBar->SetBarHeight(K_PROGRESSBAR_HEIGHT);
    m_statusBar->SetBarColor(K_PROGRESS_COLOR);

    // Resize window as needed
    m_hideProgress = lineTop + K_MARGIN;
    m_showProgress = m_statusBar->Frame().y1 + K_MARGIN;

    // The width the texts need
    float maxLabelLen = std::max(m_descStr->Frame().x1, m_descStr2->Frame().x1) + 2 * K_MARGIN * 5;
    maxLabelLen = std::max({maxLabelLen, m_innerView->Frame().x0 + m_openDirChk->Frame().x1,
                            m_innerView->Frame().x0 + m_createChk->Frame().x1});
    maxLabelLen += 2 * K_MARGIN;
    m_minWidth = std::max(maxLabelLen, 540.0f);
    ToggleWindowHeight(false);
    if (Frame().Width() < m_minWidth)
        ResizeTo(m_minWidth, Frame().Height());

    // Center window on-screen
    CenterOnScreen();

    // Change focus
    m_filePathView->MakeFocus(true);
    UpdateRecentMenus();
}



FileSplitterWindow::~FileSplitterWindow()
{
    // NewGUI port: the application hears of it here (Haiku's Quit() told it)
    (void)AppMessenger().SendMessage(M_CLOSE_FILE_SPLITTER);
}



bool FileSplitterWindow::QuitRequested()
{
    // NewGUI port: the question does not wait; the window closes when the split is done (or canceled)
    if (m_splitInProgress)
    {
        if (m_quitNow == false)
        {
            auto alert = std::make_unique<BAlert>("Quit", str(S_FORCE_SPLIT_CLOSE_WARNING), str(S_DONT_FORCE_CLOSE),
                                                  str(S_FORCE_CLOSE), "", BButtonWidth::AsUsual,
                                                  BAlertType::Warning);
            alert->SetShortcut(0L, keys::kEscape);
            (void)BAlert::Go(std::move(alert), std::make_unique<BInvoker>(
                std::make_unique<BMessage>(M_ANSWER_FORCE_CLOSE), BMessenger(this)));
            m_quitNow = true;
        }
        return false;
    }

    return BWindow::QuitRequested();
}



void FileSplitterWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_SPLIT_NOW:
        {
            if (m_splitInProgress == false)
            {
                UpdateData();
                if (m_fragmentCount == 0)
                    break;
                ToggleWindowHeight(true);
                m_cancel = false;

                BPath filePath;
                m_fileEntry.GetPath(&filePath);
                BEntry dirEntry;
                m_destDir.GetEntry(&dirEntry);
                BPath dirPath;
                dirEntry.GetPath(&dirPath);

                BMessage* data = new BMessage('splt');
                (void)data->AddString("file", filePath.Path());
                (void)data->AddString("folder", dirPath.Path());
                (void)data->AddInt64("size", (int64)m_fragmentSize);
                (void)data->AddInt32("count", m_fragmentCount);
                (void)data->AddString("separator", m_sepString.String());
                (void)data->AddPointer("cancel", (const void*)&m_cancel);
                (void)data->AddMessenger("window", BMessenger(this));
                thread_id thread = spawn_thread(_splitter, "_splitter", B_NORMAL_PRIORITY, (void*)data);
                if (thread < 0)
                {
                    delete data;
                    break;
                }
                resume_thread(thread);
                m_splitBtn->SetLabel(str(S_CANCEL));
                m_splitInProgress = true;
                SetDefaultButton(nullptr);
            }
            else
            {
                m_cancel = true;
                m_splitBtn->SetEnabled(false);
            }
            break;
        }

        case M_ANSWER_FORCE_CLOSE:
        {
            if (message->GetInt32("which", 0) == 1L && m_splitInProgress)
            {
                m_cancel = true;
                m_splitBtn->SetEnabled(false);
            }
            else if (m_splitInProgress == false)
                (void)PostMessage(kQuitRequested);
            break;
        }

        case BZR_UPDATE_PROGRESS:
        {
            float delta = message->GetFloat("delta", 0);
            int percent = (int)std::ceil(100 * ((m_statusBar->CurrentValue() + delta) / m_statusBar->MaxValue()));
            BString percentStr;
            percentStr << percent << "%";
            BString text = str(S_SPLITTING_FILE);
            text << " " << std::string(message->GetString("text", "")).c_str();
            m_statusBar->Update(delta, std::string_view(text.String()), std::string_view(percentStr.String()));
            (void)message->SendReply(BMessage('DUMB'));
            break;
        }

        case M_OPERATION_COMPLETE:
        {
            m_splitInProgress = false;
            m_splitBtn->SetEnabled(true);
            SetDefaultButton(m_splitBtn);
            status_t result = message->GetInt32(kResult, BZR_ERROR);
            m_firstChunkName = std::string(message->GetString("first_chunk", "")).c_str();
            ToggleWindowHeight(false);
            m_statusBar->Reset();

            std::unique_ptr<BAlert> alert;
            if (result == BZR_DONE)
            {
                alert = std::make_unique<BAlert>("Done", str(S_SPLIT_SUCCESS), str(S_OK), "", "",
                                                 BButtonWidth::AsUsual, BAlertType::Info);
            }
            else if (result == BZR_CANCEL)
            {
                alert = std::make_unique<BAlert>("Cancel", str(S_SPLIT_CANCEL), str(S_OK), "", "",
                                                 BButtonWidth::AsUsual, BAlertType::Warning);
            }
            else
            {
                alert = std::make_unique<BAlert>("Error", str(S_SPLIT_ERROR), str(S_OK), "", "",
                                                 BButtonWidth::AsUsual, BAlertType::Stop);
            }

            if (result == BZR_DONE && m_createChk->Value() == kControlOn)
                CreateSelfJoiner();

            // In case of no-errors with input files and output dirs, save them to recent lists
            BEntry dirEntry;
            m_destDir.GetEntry(&dirEntry);
            BPath dirPath;
            dirEntry.GetPath(&dirPath);
            if (result == BZR_DONE || result == BZR_CANCEL)
            {
                BPath path;
                m_fileEntry.GetPath(&path);
                m_recentSplitFiles->AddPath(path.Path());
                m_recentSplitDirs->AddPath(dirPath.Path());
                UpdateRecentMenus();
            }

            m_splitBtn->SetLabel(str(S_SPLIT));
            alert->SetShortcut(0L, keys::kEscape);
            (void)BAlert::Go(std::move(alert));

            if (m_openDirChk->Value() == kControlOn)
                OpenFolder(dirPath.Path());

            if (m_quitNow || (result == BZR_DONE && m_closeChk->Value() == kControlOn))
                (void)PostMessage(kQuitRequested);
            break;
        }

        case M_SELECT_SPLIT_FILE:
        {
            if (m_filePanel == NULL)
            {
                m_filePanel = std::make_unique<BFilePanel>(BFilePanelMode::Open, BMessenger(this), std::string_view(),
                                                           BNodeFlavor::File, false,
                                                           std::make_unique<BMessage>(M_SPLIT_FILE_SELECTED));
                m_filePanel->SetTitle(str(S_SPLIT_FILE_SELECT_TITLE));
            }
            (void)m_filePanel->Show();
            break;
        }

        case M_SPLIT_FILE_SELECTED: case M_TOOLS_FILE_SPLITTER:
        {
            std::string path(message->GetString("paths", ""));
            if (path.empty())
                break;

            m_filePathView->SetText(path);
            BPath parentPath;
            BPath(path.c_str()).GetParent(&parentPath);
            m_folderPathView->SetText(parentPath.Path());
            UpdateData();
            if (message->what == M_TOOLS_FILE_SPLITTER && m_customSizeView->IsEnabled())
                m_customSizeView->MakeFocus(true);
            break;
        }

        case M_SELECT_SPLIT_FOLDER:
        {
            if (m_dirPanel == NULL)
            {
                m_dirPanel = std::make_unique<SelectDirPanel>(BMessenger(this), std::string_view(),
                                                              std::make_unique<BMessage>(M_SPLIT_FOLDER_SELECTED));
                m_dirPanel->SetButtonLabel(BFilePanelButton::Default, str(S_SPLIT_FOLDER_SELECT));
                m_dirPanel->SetTitle(str(S_SPLIT_FOLDER_SELECT_TITLE));
            }
            (void)m_dirPanel->Show();
            break;
        }

        case M_SPLIT_FOLDER_SELECTED:
        {
            std::string path(message->GetString("paths", ""));
            if (path.empty() == false)
                m_folderPathView->SetText(path);
            break;
        }

        case M_CUSTOM_SIZE:
        {
            m_customSizeView->SetEnabled(true);
            m_prefixField->SetEnabled(true);
            UpdateData();
            break;
        }

        case M_PREDEFINED_SIZE:
        {
            m_customSizeView->SetText("");
            m_customSizeView->SetEnabled(false);
            m_prefixField->SetEnabled(false);
            UpdateData();
            break;
        }

        case M_UPDATE_DATA: case M_SEPARATOR_CHANGED:
        {
            UpdateData();
            break;
        }

        case M_RECENT_SPLIT_FILE:
        {
            // the path the recent item has (not its label, which may show the name only)
            m_filePathView->SetText(message->GetString(kRecentSplitFile, ""));
            break;
        }

        case M_RECENT_SPLIT_DIR:
        {
            m_folderPathView->SetText(message->GetString(kRecentSplitDir, ""));
            break;
        }

        case kSimpleData:
        {
            // Handle drag 'n drop from the file manager (NewGUI: the paths in "paths")
            std::string path(message->GetString("paths", ""));
            BEntry entry(path.c_str(), true);
            BPath entryPath;
            entry.GetPath(&entryPath);
            if (entry.IsFile())                             // File is dropped
                m_filePathView->SetText(entryPath.Path());
            else if (entry.IsDirectory())                  // Folder is dropped
                m_folderPathView->SetText(entryPath.Path());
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



void FileSplitterWindow::ToggleWindowHeight(bool expand)
{
    // NewGUI port: at once (Haiku's version animated it); the height is fixed by the size limits
    float height = expand ? m_showProgress : m_hideProgress;
    SetSizeLimits(m_minWidth, kSizeUnlimited, height, height);
    ResizeTo(Frame().Width(), height);
}



void FileSplitterWindow::UpdateData()
{
    // Updates the filename entry, folder entry, size and number of pieces display etc
    m_fragmentCount = m_fragmentSize = 0;
    m_fileEntry.SetTo(std::string(m_filePathView->Text()).c_str(), true);
    m_destDir.SetTo(std::string(m_folderPathView->Text()).c_str());
    m_sepString = std::string(m_separatorView->Text()).c_str();
    if (m_sepString.Length() == 0)
        m_sepString = "_";

    if (m_fileEntry.Exists() && m_fileEntry.IsFile())
    {
        off_t size;
        m_fileEntry.GetSize(&size);
        BString sizeStr = LocaleStringFromBytes(size);
        if (size > 1024L)
            sizeStr << "  " << "(" << CommaFormatString(size) << " " << str(S_PREFIX_BYTES) << ")";
        m_sizeStr->SetText(sizeStr.String());

        // Determine the size of each piece that the user has selected in bytes
        int64 fragmentSize = 0;
        if (m_customSizeView->IsEnabled())
        {
            BString val;
            val << std::string(m_customSizeView->Text()).c_str();
            val << " ";
            switch (m_prefixPopUp->FindMarkedIndex())
            {
                case 0: val << "bytes"; break;
                case 1: val << "KiB"; break;
                case 2: val << "MiB"; break;
                case 3: val << "GiB"; break;
                default:
                    break;
            }
            fragmentSize = BytesFromString((char*)val.String());
        }
        else               // Predefined size
        {
            BString sizeLabel = m_sizePopUp->FindMarked()->Label().c_str();
            int32 index = sizeLabel.FindFirst("-");
            sizeLabel.Truncate(index - 1);
            fragmentSize = BytesFromString((char*)sizeLabel.String());
        }
        m_fragmentSize = fragmentSize > 0 ? (uint64)fragmentSize : 0;

        m_piecesStr->SetHighColor(K_BLACK_COLOR);
        if (fragmentSize > 0)
        {
            int64 noOfPieces = size / fragmentSize;
            if (noOfPieces <= 0 && m_customSizeView->TextView()->Text().empty() == false)
            {
                m_piecesStr->SetText(str(S_WRONG_SPLIT_SIZE));
                m_piecesStr->SetHighColor(gfx::Color::FromRgba8(210, 0, 0, 255));
            }
            else if (noOfPieces > kMaxFragmentCount)
            {
                m_piecesStr->SetText(str(S_TOO_MANY_PIECES));
                m_piecesStr->SetHighColor(gfx::Color::FromRgba8(0, 0, 210, 255));
            }
            else
            {
                m_fragmentCount = (uint16)noOfPieces;
                if ((int64)(m_fragmentCount * m_fragmentSize) < size)
                    m_fragmentCount++;
                BString temp;
                temp << m_fragmentCount;
                m_piecesStr->SetText(temp.String());
            }
        }
        else if (fragmentSize < 0)
        {
            m_piecesStr->SetText(str(S_WRONG_SPLIT_SIZE));
            m_piecesStr->SetHighColor(gfx::Color::FromRgba8(210, 0, 0, 255));
        }
        else
            m_piecesStr->SetText("-");

        m_statusBar->SetMaxValue((float)size);
    }
    else
    {
        m_sizeStr->SetText("-");
        m_piecesStr->SetText("-");
    }

    m_splitBtn->SetEnabled(m_splitInProgress || (m_fragmentCount > 0 && m_fragmentSize > 0
                           && m_destDir.InitCheck() == B_OK && m_separatorView->TextView()->Text().empty() == false));
}



void FileSplitterWindow::UpdateRecentMenus()
{
    m_recentSplitFiles->UpdateMenu(m_fileMenu, kRecentSplitFile, BMessenger());
    m_recentSplitDirs->UpdateMenu(m_folderMenu, kRecentSplitDir, BMessenger());
}



void FileSplitterWindow::CreateSelfJoiner()
{
    // NewGUI port: a shell script beside the pieces joins them (Haiku's version copied its JoinerStub
    // program there and gave it the name of the first piece and the separator as resources)
    BEntry dirEntry;
    m_destDir.GetEntry(&dirEntry);
    BPath dirPath;
    dirEntry.GetPath(&dirPath);
    BString firstChunk = dirPath.Path();
    firstChunk << "/" << m_firstChunkName;

    BString baseName;
    std::vector<std::string> chunks = ChunkPaths(firstChunk.String(), m_sepString.String(), &baseName);
    if (chunks.empty())
        return;

    auto quote = [](const std::string& text)
    {
        std::string quoted = "'";
        for (char c : text)
            quoted += c == '\'' ? std::string("'\\''") : std::string(1, c);
        return quoted + "'";
    };

    // The names only in quotes, never in a comment (a line break in a name would end it), and after
    // "--" (a name starting with '-' is no option)
    std::string script = "#!/bin/sh\n# Joins the pieces made by Beezer\ncd \"$(dirname \"$0\")\" || exit 1\ncat --";
    for (const std::string& chunk : chunks)
        script += " " + quote(chunk.substr(chunk.rfind('/') + 1));
    script += " > " + quote("./" + std::string(baseName.String())) + "\n";

    BString name = str(S_STUB_NAME);
    name.IReplaceAll("%s", baseName.String());
    BString scriptPath = dirPath.Path();
    scriptPath << "/" << name;
    BFile scriptFile(scriptPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
    if (scriptFile.InitCheck() != B_OK)
        return;
    (void)scriptFile.Write(script.data(), script.size());
    scriptFile.Unset();
    chmod(scriptPath.String(), 0755);
}



int32 FileSplitterWindow::_splitter(void* arg)
{
    // The thread that does controls the split process
    std::unique_ptr<BMessage> data(static_cast<BMessage*>(arg));
    BMessenger window = data->GetMessenger("window", BMessenger());
    BEntry fileEntry(std::string(data->GetString("file", "")).c_str(), true);
    BDirectory destDir(std::string(data->GetString("folder", "")).c_str());
    std::string separator(data->GetString("separator", "_"));
    volatile bool* cancel = static_cast<volatile bool*>(const_cast<void*>(data->GetPointer("cancel", NULL)));

    BString firstChunkName;
    status_t result = SplitFile(&fileEntry, &destDir, &window, (uint64)data->GetInt64("size", 0),
                                (uint16)data->GetInt32("count", 0), const_cast<char*>(separator.c_str()),
                                firstChunkName, cancel);

    BMessage completeMsg(M_OPERATION_COMPLETE);
    (void)completeMsg.AddInt32(kResult, result);
    (void)completeMsg.AddString("first_chunk", firstChunkName.String());
    (void)window.SendMessage(completeMsg);
    return result;
}
