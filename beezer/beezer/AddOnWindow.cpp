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
#include <libngui/Font.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <algorithm>
#include <filesystem>
#include <system_error>

#include <beezer/AddOnWindow.hpp>
#include <beezer/AppConstants.hpp>
#include <libbeezer/Archiver.hpp>
#include <beezer/ArchiverMgr.hpp>
#include <beezer/BarberPole.hpp>
#include <beezer/BeezerStringView.hpp>
#include <beezer/BevelView.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/FSUtils/FSUtils.hpp>
#include <beezer/ImageLoader.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/LocalUtils.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <libbeezer/Shared.hpp>
#include <beezer/UIConstants.hpp>



namespace {


const uint32 M_ANSWER_FORCE_CLOSE = 'afcl';
const uint32 M_CREATE_DONE = 'qcdn';

// The fields of the thread's message (MsgConstants' kCancel would be ambiguous with NewGUI's)
const char* const kArchiverField = "bzr:archiver";
const char* const kCancelField = "bzr:cancel";
const char* const kWindowField = "bzr:window";
const char* const kArchiveField = "bzr:archive_path";

// B_FOLLOW_LEFT_RIGHT, B_FOLLOW_LEFT | B_FOLLOW_BOTTOM and B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM
constexpr BResizingMode kFollowLeftRight = {BHorizontalFollow::LeftRight, BVerticalFollow::Top};
constexpr BResizingMode kFollowLeftRightBottom = {BHorizontalFollow::LeftRight, BVerticalFollow::Bottom};
constexpr BResizingMode kFollowLeftBottom = {BHorizontalFollow::Left, BVerticalFollow::Bottom};
constexpr BResizingMode kFollowRightBottom = {BHorizontalFollow::Right, BVerticalFollow::Bottom};

// The colors of the status line
constexpr gfx::Color SC_READY = gfx::Color::FromRgba8(0, 128, 0, 255);
constexpr gfx::Color SC_NOT_READY = gfx::Color::FromRgba8(0, 0, 0, 255);
constexpr gfx::Color SC_DIR_MISSING = gfx::Color::FromRgba8(182, 0, 0, 255);
constexpr gfx::Color SC_OVERWRITE = gfx::Color::FromRgba8(128, 0, 0, 255);
constexpr gfx::Color SC_BUSY = gfx::Color::FromRgba8(0, 0, 128, 255);


// The folder the paths have in common
std::filesystem::path CommonFolder(const std::vector<std::string>& paths)
{
    std::filesystem::path common = std::filesystem::path(paths.front()).parent_path();
    for (const std::string& path : paths)
    {
        std::filesystem::path parent = std::filesystem::path(path).parent_path();
        while (common.has_relative_path()
               && std::mismatch(common.begin(), common.end(), parent.begin(), parent.end()).first != common.end())
        {
            common = common.parent_path();
        }
    }
    return common;
}


} // namespace



AddOnWindow::AddOnWindow(const std::vector<std::string>& paths)
    : BWindow(gfx::Rect{10, 10, 420, 475}, str(S_TA_TITLE), BWindowLook::Titled, BWindowFeel::Normal,
              BWindowFlag::NotZoomable),
      m_backViewAlt(NULL),
      m_arkSettingsMenuField(NULL),
      m_tempDir(NULL),
      m_readyMode(true),
      m_inProgress(false),
      m_quitNow(false),
      m_cancel(false),
      m_strWidthOfArkTypes(0)
{
    auto add = [](BView* parent, auto view) { auto* raw = view.get(); parent->AddChild(std::move(view)); return raw; };

    gfx::Rect bounds = Bounds();
    auto backView = std::make_unique<BevelView>(bounds, "AddOnWindow:BackView", btOutset, kFollowAll,
                                                BViewFlag::WillDraw);
    m_backView = backView.get();
    m_backView->SetViewColor(K_BACKGROUND_COLOR);
    AddChild(std::move(backView));

    // backViewMain will hold all controls that are to be shown when files/folders are really selected
    // otherwise it will be hidden and a message like "Drop files here to archive" will be shown using
    // the alternate Back View
    m_backViewMain = add(m_backView, std::make_unique<BevelView>(bounds.InsetByCopy(4, 2), "AddOnWindow:BackViewMain",
                                                                 btNoBevel, kFollowAll, BViewFlag::WillDraw));
    m_backViewMain->SetViewColor(K_BACKGROUND_COLOR);
    float mainWidth = m_backViewMain->Frame().Width();

    float divider = 0;
    for (const char* label : {str(S_TA_ARCHIVE_NAME), str(S_TA_ARCHIVE_TYPE), str(S_TA_PASSWORD)})
        divider = std::max(divider, m_backViewMain->StringWidth(label));
    divider += 10;

    auto fileName = std::make_unique<BTextControl>(gfx::Rect{K_MARGIN, 2 * K_MARGIN, mainWidth - K_MARGIN,
                                                             2 * K_MARGIN + 1},
                                                   "AddOnWindow:fileName", str(S_TA_ARCHIVE_NAME), "", nullptr,
                                                   kFollowLeftRight);
    fileName->SetModificationMessage(std::make_unique<BMessage>(M_FILENAME_CHANGED));
    fileName->ResizeToPreferred();
    fileName->ResizeTo(mainWidth - 2 * K_MARGIN, fileName->Frame().Height());
    fileName->SetDivider(divider);
    for (char character : {':', '*', '?'})
        fileName->TextView()->DisallowChar(character);
    m_fileName = add(m_backViewMain, std::move(fileName));

    // The archive types; the default one from the preferences, else the last one (NewGUI port: the
    // window's own menu, whose items come to the window)
    m_arkTypes = ArchiveTypesAndExtensions();
    auto arkTypePopUp = std::make_unique<BPopUpMenu>("");
    m_arkTypePopUp = arkTypePopUp.get();
    for (const auto& [type, extension] : m_arkTypes)
    {
        auto clickMsg = std::make_unique<BMessage>(M_ARK_TYPE_SELECTED);
        (void)clickMsg->AddString(kText, extension);
        m_arkTypePopUp->AddItem(std::make_unique<BMenuItem>(type, std::move(clickMsg)));
    }
    float typeTop = m_fileName->Frame().y1 + K_MARGIN;
    m_arkTypeField = add(m_backViewMain, std::make_unique<BMenuField>(gfx::Rect{K_MARGIN, typeTop, mainWidth,
                                                                                typeTop + 1},
                                                                      "AddOnWindow:ArkTypeField",
                                                                      str(S_TA_ARCHIVE_TYPE), std::move(arkTypePopUp)));
    m_arkTypeField->ResizeToPreferred();
    m_arkTypeField->SetDivider(divider + 2);

    if (m_arkTypes.empty() == false)
    {
        std::string arkType(_prefs_misc.GetString(kPfDefaultArk, ""));
        BMenuItem* item = arkType.empty() ? NULL : m_arkTypePopUp->FindItem(arkType);
        if (item == NULL)
            item = m_arkTypePopUp->ItemAt(m_arkTypePopUp->CountItems() - 1);
        item->SetMarked(true);
        m_fileName->SetText(m_arkTypes[m_arkTypePopUp->IndexOf(item)].second);

        // Interface headache! Calculate maximum width of labels of each archiver listed in the
        // ark types field, grr!!
        for (const auto& type : m_arkTypes)
            m_strWidthOfArkTypes = std::max(m_strWidthOfArkTypes, m_backViewMain->StringWidth(type.first));
        m_strWidthOfArkTypes += m_arkTypeField->Divider() + 2 * K_MARGIN + 35;
    }
    else
    {
        // NewGUI port: the window stays, unable to create (Haiku's version closed it)
        m_readyMode = false;
        (void)BAlert::Go(std::make_unique<BAlert>("error", str(S_TA_FATAL), str(S_OK), "", "", BButtonWidth::AsUsual,
                                                  BAlertType::Stop));
    }

    float passwordTop = m_arkTypeField->Frame().y1 + K_MARGIN;
    m_password = add(m_backViewMain, std::make_unique<BTextControl>(gfx::Rect{K_MARGIN, passwordTop,
                                                                              divider + 2 * K_MARGIN + 80,
                                                                              passwordTop + 1},
                                                                    "AddOnWindow:Password", str(S_TA_PASSWORD), "",
                                                                    nullptr));
    m_password->ResizeToPreferred();
    m_password->ResizeTo(divider + K_MARGIN + 80, m_password->Frame().Height());
    m_password->TextView()->HideTyping(true);
    m_password->SetDivider(divider);

    FontHeight fntHt;
    BFont::Plain().GetHeight(&fntHt);
    float fontHeight = fntHt.ascent + fntHt.descent + 1;
    float sepTop = bounds.y1 - fontHeight - 4;
    auto* sepView2 = add(m_backView, std::make_unique<BevelView>(gfx::Rect{-1, sepTop, bounds.x1, sepTop + 1},
                                                                 "AddOnWindow:sepView2", btInset,
                                                                 kFollowLeftRightBottom, BViewFlag::WillDraw));
    float sepBottom = sepView2->Frame().y1;

    m_helpBtn = add(m_backView, std::make_unique<BButton>(gfx::Rect{K_MARGIN, sepBottom - K_MARGIN - K_BUTTON_HEIGHT - 4,
                                                                    K_MARGIN + K_BUTTON_WIDTH, sepBottom - K_MARGIN - 4},
                                                          "AddOnWindow:HelpButton", str(S_TA_HELP),
                                                          std::make_unique<BMessage>(M_ADDON_HELP), kFollowLeftBottom));
    m_createBtn = add(m_backView, std::make_unique<BButton>(gfx::Rect{bounds.x1 - K_MARGIN - 4 - K_BUTTON_WIDTH,
                                                                      sepBottom - K_MARGIN - K_BUTTON_HEIGHT - 4,
                                                                      bounds.x1 - K_MARGIN - 4, sepBottom - K_MARGIN - 4},
                                                            "AddOnWindow:CreateBtn", str(S_TA_CREATE),
                                                            std::make_unique<BMessage>(M_ADDON_CREATE),
                                                            kFollowRightBottom));
    SetDefaultButton(m_createBtn);
    m_createBtn->SetEnabled(false);

    if (paths.empty())
    {
        // No files yet: a prompt to drop them
        m_readyMode = false;
        m_backViewMain->Hide();

        float altBottom = bounds.y1 - 2 - (2 * K_MARGIN + K_BUTTON_HEIGHT + 4 + fontHeight + 2);
        m_backViewAlt = add(m_backView, std::make_unique<BevelView>(gfx::Rect{2, 2, bounds.x1 - 2, altBottom},
                                                                    "AddOnWindow:BackViewAlt", btInset, kFollowAll,
                                                                    BViewFlag::WillDraw));
        m_backViewAlt->SetViewColor(gfx::Color::FromRgba8(0, 0, 0, 255));

        auto dropStr = std::make_unique<BeezerStringView>(gfx::Rect{2 * K_MARGIN, 4 * K_MARGIN, 2 * K_MARGIN + 1,
                                                                    4 * K_MARGIN + 1},
                                                          "AddOnWindow:DropStr", str(S_TA_PROMPT_DROP));
        BFont font = BFont::Bold();
        font.SetSize(BFont::Plain().Size() + 4);
        dropStr->SetFont(font);
        dropStr->SetHighColor(K_STARTUP_MAIN_HEADING);
        dropStr->ResizeToPreferred();
        if (std::shared_ptr<BBitmap> bmp = LoadPng(ImageDirectory() / "Background.png"))
        {
            m_backViewAlt->SetViewBitmap(*bmp);
            dropStr->SetViewBitmap(*bmp);
        }
        BeezerStringView* drop = add(m_backViewAlt, std::move(dropStr));

        // Resize window
        ResizeTo(std::max(350.0f, drop->Frame().x1 + 2 * K_MARGIN + 2), Frame().Height());
    }

    bounds = Bounds();
    m_statusStr = add(m_backView, std::make_unique<BeezerStringView>(gfx::Rect{K_MARGIN, bounds.y1 - 2 - fontHeight,
                                                                               bounds.x1 - K_MARGIN, bounds.y1 - 1},
                                                                     "AddOnWindow:StatusStr", "", kFollowLeftRightBottom));
    m_statusStr->SetViewColor(K_BACKGROUND_COLOR);
    m_statusStr->SetFontSize(std::min(10.0f, BFont::Plain().Size() - 1));
    gfx::Rect statusFrame = m_statusStr->Frame();
    float width, height;
    m_statusStr->GetPreferredSize(&width, &height);
    m_statusStr->MoveTo(gfx::Point{statusFrame.x0, bounds.y1 - height + 2});
    m_statusStr->ResizeTo(statusFrame.Width(), height - 2);
    UpdateStatus(m_readyMode ? str(S_TA_READY) : str(S_TA_NOT_READY));

    // The progress: a barber pole and the file being added, shown while creating
    float addTop = m_password->Frame().y1 + K_MARGIN;
    m_addView = add(m_backViewMain, std::make_unique<BevelView>(gfx::Rect{K_MARGIN, addTop,
                                                                          m_backViewMain->Bounds().x1 - K_MARGIN,
                                                                          addTop + 1},
                                                                "AddOnWindow:AddView", btInset, kFollowLeftRight,
                                                                BViewFlag::WillDraw));
    m_barberPole = add(m_addView, std::make_unique<BarberPole>(gfx::Rect{K_MARGIN, K_MARGIN, K_MARGIN + 1,
                                                                         K_MARGIN + fontHeight + K_MARGIN},
                                                               "AddOnWindow:BarberPole"));
    m_barberPole->ResizeToPreferred();
    gfx::Rect poleFrame = m_barberPole->Frame();
    m_addingFileStr = add(m_addView, std::make_unique<BStringView>(gfx::Rect{poleFrame.x1 + K_MARGIN, K_MARGIN + 1,
                                                                             m_addView->Bounds().x1 - K_MARGIN,
                                                                             poleFrame.y1},
                                                                   "AddOnWindow:AddingFileStr", str(S_TA_ADDING),
                                                                   kFollowLeftRight));
    m_addView->ResizeTo(m_addView->Frame().Width(), poleFrame.y1 + K_MARGIN);
    m_addView->Hide();

    ResizeTo(Frame().Width(), m_password->Frame().y1 + 3 * K_MARGIN + K_BUTTON_HEIGHT + m_statusStr->Frame().Height()
             + 12);

    // Center window on-screen
    CenterOnScreen();

    // Constrain the size of the window: as wide as the buttons need, the height fixed (NewGUI has no
    // B_NOT_V_RESIZABLE, the size limits keep it)
    float w = std::max(3 * K_MARGIN + 2 * K_BUTTON_WIDTH + 16, Bounds().Width());
    SetSizeLimits(w, kSizeUnlimited, Bounds().Height(), Bounds().Height());

    if (paths.empty() == false && m_arkTypes.empty() == false)
        SetPaths(paths);

    CreateArchiverAndMenus();
    ValidateData();
}



AddOnWindow::~AddOnWindow()
{
    // NewGUI port: the application hears of it here (Haiku's Quit() told it). The settings menu
    // goes with the window's views; the archiver does not touch it.
    m_archiver.reset();
    if (m_tempDir)
    {
        RemoveDirectory(m_tempDir);
        delete m_tempDir;
    }
    (void)AppMessenger().SendMessage(M_CLOSE_ADDON);
}



std::string AddOnWindow::ArchivePath() const
{
    return std::string(m_fileName->Text());
}



bool AddOnWindow::QuitRequested()
{
    // NewGUI port: the question does not wait; the window closes when the archive is done (or cancelled)
    if (m_inProgress)
    {
        if (m_quitNow == false)
        {
            auto alert = std::make_unique<BAlert>("Quit", str(S_FORCE_ADDON_CLOSE_WARNING), str(S_DONT_FORCE_CLOSE),
                                                  str(S_FORCE_CLOSE), "", BButtonWidth::AsUsual, BAlertType::Warning);
            alert->SetShortcut(0L, keys::kEscape);
            (void)BAlert::Go(std::move(alert), std::make_unique<BInvoker>(
                std::make_unique<BMessage>(M_ANSWER_FORCE_CLOSE), BMessenger(this)));
            m_quitNow = true;
        }
        return false;
    }

    return BWindow::QuitRequested();
}



void AddOnWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case BZR_UPDATE_PROGRESS:
        {
            BString buf = str(S_TA_ADDING);
            buf << std::string(message->GetString("text", "")).c_str();
            m_addingFileStr->SetText(buf.String());
            (void)message->SendReply(BMessage('DUMB'));
            break;
        }

        case M_CREATE_DONE:
        {
            CreateDone(message);
            break;
        }

        case M_ADDON_CREATE:
        {
            if (m_inProgress == false)
                StartCreating();
            else
            {
                // Cancel: the window closes when the thread is done
                m_cancel = true;
                m_createBtn->SetEnabled(false);
                m_quitNow = true;
            }
            break;
        }

        case M_ANSWER_FORCE_CLOSE:
        {
            if (m_inProgress == false)
                (void)PostMessage(kQuitRequested);
            else if (message->GetInt32("which", 0) == 1L)
            {
                m_cancel = true;
                m_createBtn->SetEnabled(false);
            }
            break;
        }

        case M_FILENAME_CHANGED:
        {
            ValidateData();
            break;
        }

        case M_ADDON_HELP:
        {
            // A cry for help! we aren't very helpful but atleast we can pass on the message :)
            (void)AppMessenger().SendMessage(*message);
            break;
        }

        case M_ARK_TYPE_SELECTED:
        {
            ReplaceExtensionWith(std::string(message->GetString(kText, "")).c_str());
            CreateArchiverAndMenus();
            ValidateData();
            break;
        }

        case BZR_MENUITEM_SELECTED:
        {
            // An archiver's menu item has been toggled (we should toggle it to be precise)
            ToggleArchiverMenuItem(m_archiver.get(), message);
            break;
        }

        case kSimpleData:
        {
            // Files dropped on the window, while it waits for them (NewGUI: their paths in "paths")
            if (m_readyMode == false && m_inProgress == false && m_arkTypes.empty() == false
                && message->WasDropped() && message->HasData("paths"))
            {
                std::vector<std::string> paths;
                for (int32 i = 0; auto value = message->FindString("paths", i); i++)
                    paths.emplace_back(*value);
                if (paths.empty())
                    break;

                m_backViewAlt->Hide();
                m_backViewMain->Show();
                SetPaths(paths);
                CreateArchiverAndMenus();
                ValidateData();
            }
            break;
        }

        default:
            BWindow::MessageReceived(message);
            break;
    }
}



void AddOnWindow::StartCreating()
{
    if (m_archiver == NULL || m_paths.empty())
        return;

    // The files relative to the folder they have in common
    std::filesystem::path launchDir = CommonFolder(m_paths);
    auto data = std::make_unique<BMessage>(M_ADDON_CREATE);
    for (const std::string& path : m_paths)
        (void)data->AddString(kPath, std::filesystem::path(path).lexically_relative(launchDir).string());
    (void)data->AddString(kLaunchDir, launchDir.string());
    (void)data->AddString(kArchiveField, ArchivePath());
    (void)data->AddPointer(kArchiverField, m_archiver.get());
    (void)data->AddPointer(kCancelField, (const void*)&m_cancel);
    (void)data->AddMessenger(kWindowField, BMessenger(this));

    if (m_password->TextView()->TextLength() > 0)
        m_archiver->SetPassword(std::string(m_password->Text()).c_str());
    else
        m_archiver->SetPassword("");

    // Deleting existing file if any
    BEntry existing(ArchivePath().c_str());
    if (existing.Exists())
        (void)existing.Remove();

    m_cancel = false;
    BMessage* threadData = data.release();
    thread_id thread = spawn_thread(_creator, "_creator", B_NORMAL_PRIORITY, threadData);
    if (thread < 0)
    {
        delete threadData;
        return;
    }

    m_inProgress = true;
    UpdateStatus(str(S_TA_BUSY));
    m_createBtn->SetLabel(str(S_CANCEL));
    SetDefaultButton(nullptr);
    EnableControls(false);

    float grow = m_addView->Frame().Height() + K_MARGIN;
    SetSizeLimits(0, kSizeUnlimited, 0, kSizeUnlimited);
    ResizeBy(0, grow);
    SetSizeLimits(std::max(3 * K_MARGIN + 2 * K_BUTTON_WIDTH + 16, Bounds().Width()), kSizeUnlimited,
                  Bounds().Height(), Bounds().Height());
    m_addingFileStr->SetText(str(S_TA_ADDING));
    m_barberPole->SetValue(true, false);
    m_addView->Show();

    resume_thread(thread);
}



void AddOnWindow::CreateDone(const BMessage* message)
{
    m_inProgress = false;
    m_barberPole->SetValue(false, false);
    status_t result = message->GetInt32(kResult, BZR_ERROR);

    // Cancelled: no half archive is left (an archive of that name was removed before creating)
    if (m_cancel)
    {
        BEntry partial(ArchivePath().c_str());
        if (partial.Exists())
            (void)partial.Remove();
    }

    // NewGUI port: an error keeps the window open with the error in the status line (Haiku's
    // version closed it whatever came of it)
    if (result == BZR_DONE || m_cancel || m_quitNow)
    {
        (void)PostMessage(kQuitRequested);
        return;
    }

    m_addView->Hide();
    float shrink = m_addView->Frame().Height() + K_MARGIN;
    SetSizeLimits(0, kSizeUnlimited, 0, kSizeUnlimited);
    ResizeBy(0, -shrink);
    SetSizeLimits(std::max(3 * K_MARGIN + 2 * K_BUTTON_WIDTH + 16, Bounds().Width()), kSizeUnlimited,
                  Bounds().Height(), Bounds().Height());
    m_createBtn->SetLabel(str(S_TA_CREATE));
    m_createBtn->SetEnabled(true);
    SetDefaultButton(m_createBtn);
    EnableControls(true);
    if (m_archiver && m_archiver->SupportsPassword() == false)
        m_password->SetEnabled(false);
    UpdateStatus(str(S_TA_ERROR));
}



int32 AddOnWindow::_creator(void* arg)
{
    // Thread that creates the archive and tells the window
    std::unique_ptr<BMessage> msg(static_cast<BMessage*>(arg));
    Archiver* ark = static_cast<Archiver*>(const_cast<void*>(msg->GetPointer(kArchiverField, NULL)));
    volatile bool* cancel = static_cast<volatile bool*>(const_cast<void*>(msg->GetPointer(kCancelField, NULL)));
    BMessenger window = msg->GetMessenger(kWindowField, BMessenger());
    BPath archivePath(std::string(msg->GetString(kArchiveField, "")).c_str());
    std::string launchDir(msg->GetString(kLaunchDir, ""));

    BMessage newlyAddedPaths;
    status_t result = ark->Create(&archivePath, launchDir.c_str(), msg.get(), &newlyAddedPaths, &window, cancel);

    BMessage backMessage(M_CREATE_DONE);
    (void)backMessage.AddInt32(kResult, result);
    (void)window.SendMessage(backMessage);
    return result;
}



void AddOnWindow::EnableControls(bool enable)
{
    m_fileName->SetEnabled(enable);
    m_arkTypeField->SetEnabled(enable);

    if (m_arkSettingsMenuField)
        m_arkSettingsMenuField->SetEnabled(enable);

    m_password->SetEnabled(enable);
}



void AddOnWindow::CreateArchiverAndMenus()
{
    if (m_readyMode == false)
        return;

    if (m_arkSettingsMenuField)
    {
        (void)m_backViewMain->RemoveChild(m_arkSettingsMenuField);
        m_arkSettingsMenuField = NULL;
    }
    m_archiver.reset();

    BMenuItem* marked = m_arkTypePopUp->FindMarked();
    if (marked == NULL)
        return;

    status_t result;
    m_archiver.reset(NewArchiver(marked->Label().c_str(), true, &result));
    if (result != BZR_DONE)
    {
        m_archiver.reset();
        m_password->SetEnabled(false);
        return;
    }

    m_archiver->SetIconList(_glob_bitmap_pool->m_iconList);
    m_archiver->SetSettingsDirectoryPath(SettingsDirectory());
    if (m_archiver->NeedsTempDirectory())
    {
        if (m_tempDir == NULL)
            m_tempDirPath = CreateTempDirectory(NULL, &m_tempDir, true);
        m_archiver->SetTempDirectoryPath(m_tempDirPath.String());
    }
    m_archiver->LoadSettingsMenu();

    // The archiver's settings beside its type (NewGUI port: the field owns the menu, the archiver
    // still reads it)
    if (std::unique_ptr<BMenu> settingsMenu = m_archiver->ReleaseSettingsMenu())
    {
        gfx::Rect typeFrame = m_arkTypeField->Frame();
        auto field = std::make_unique<BMenuField>(gfx::Rect{m_strWidthOfArkTypes, typeFrame.y0,
                                                            m_backViewMain->Bounds().x1 - K_MARGIN, typeFrame.y0 + 1},
                                                  "AddOnWindow:ArkSettingsMenuField", str(S_TA_SETTINGS),
                                                  std::move(settingsMenu));
        field->ResizeToPreferred();
        field->SetDivider(m_backViewMain->StringWidth(str(S_TA_SETTINGS)) + 10);
        m_arkSettingsMenuField = field.get();
        m_backViewMain->AddChild(std::move(field));
    }

    if (m_archiver->SupportsPassword())
        m_password->SetEnabled(true);
    else
    {
        m_password->SetEnabled(false);
        m_password->SetText("");
    }
}



bool AddOnWindow::ReplaceExtensionWith(const char* newExt)
{
    int32 start, end;
    BTextView* fileNameView = m_fileName->TextView();
    fileNameView->GetSelection(&start, &end);

    std::string existingName(m_fileName->Text());
    bool replacedExt = false;

    // The longest extension the name ends with (".tar.gz" before ".gz")
    const std::string* found = NULL;
    for (const auto& type : m_arkTypes)
    {
        const std::string& extension = type.second;
        if (existingName.size() >= extension.size()
            && existingName.compare(existingName.size() - extension.size(), extension.size(), extension) == 0
            && (found == NULL || extension.size() > found->size()))
        {
            found = &extension;
        }
    }

    std::string newName = existingName;
    if (found != NULL)
    {
        newName.replace(newName.size() - found->size(), found->size(), newExt);
        replacedExt = true;
    }
    else
        newName += newExt;

    m_fileName->SetText(newName);
    fileNameView->Select(start, end);
    return replacedExt;
}



void AddOnWindow::UpdateStatus(const char* text)
{
    if (strcmp(text, str(S_TA_OVERWRITE)) == 0)
        m_statusStr->SetHighColor(SC_OVERWRITE);
    else if (strcmp(text, str(S_TA_READY)) == 0)
        m_statusStr->SetHighColor(SC_READY);
    else if (strcmp(text, str(S_TA_DIR_MISSING)) == 0 || strcmp(text, str(S_TA_ERROR)) == 0)
        m_statusStr->SetHighColor(SC_DIR_MISSING);
    else if (strcmp(text, str(S_TA_BUSY)) == 0)
        m_statusStr->SetHighColor(SC_BUSY);
    else
        m_statusStr->SetHighColor(SC_NOT_READY);

    m_statusStr->SetText(text);
}



void AddOnWindow::ValidateData()
{
    if (m_inProgress)
        return;

    bool valid = true;
    if (m_readyMode == true)
    {
        BEntry entry(ArchivePath().c_str(), false);
        if (entry.Exists() == true)
            UpdateStatus(str(S_TA_OVERWRITE));
        else
            UpdateStatus(str(S_TA_READY));

        // The folder of the archive must be there, given by a full path (NewGUI port: the root folder
        // too, which Haiku's version took for a missing one)
        const std::string name = ArchivePath();
        std::filesystem::path archivePath(name);
        m_archiveDirPath = archivePath.parent_path().c_str();
        bool badName = archivePath.is_absolute() == false || archivePath.has_filename() == false
                       || name.find("//") != std::string::npos;    // error as it is like /boot//a.zip

        BEntry dirEntry(m_archiveDirPath.String(), false);
        if (badName || dirEntry.Exists() == false || dirEntry.IsDirectory() == false)
        {
            UpdateStatus(str(S_TA_DIR_MISSING));
            valid = false;
        }

        if (m_archiver == NULL)
            valid = false;
    }
    else
    {
        valid = false;
        if (m_arkTypes.empty() == false)
            UpdateStatus(str(S_TA_NOT_READY));
    }

    m_createBtn->SetEnabled(m_readyMode && valid);
}



void AddOnWindow::SetPaths(const std::vector<std::string>& paths)
{
    // It is now in ready mode
    m_paths.clear();
    for (const std::string& path : paths)
    {
        std::error_code error;
        std::filesystem::path absolute = std::filesystem::absolute(path, error);
        std::string normal = (error ? std::filesystem::path(path) : absolute.lexically_normal()).string();
        while (normal.size() > 1 && normal.back() == '/')
            normal.pop_back();
        m_paths.push_back(normal);
    }
    m_archiveDirPath = CommonFolder(m_paths).c_str();

    // One file: its name with the extension; more: "Archive" in their folder
    if (m_paths.size() == 1)
    {
        m_fileName->SetText(m_paths.front());
    }
    else
    {
        BString buf = m_archiveDirPath;
        if (buf != "/")
            buf << "/";
        buf << "Archive";
        m_fileName->SetText(buf.String());
    }

    BMenuItem* marked = m_arkTypePopUp->FindMarked();
    int32 index = marked ? m_arkTypePopUp->IndexOf(marked) : 0;
    ReplaceExtensionWith(m_arkTypes[index].second.c_str());
    m_readyMode = true;
}
