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
#include <FindDirectory.h>
#include <Path.h>

#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/Message.hpp>

#include <stdlib.h>

#include <filesystem>

#include <beezer/AboutWindow.hpp>
#include <beezer/AddOnWindow.hpp>
#include <beezer/AppConstants.hpp>
#include <libbeezer/Archiver.hpp>
#include <beezer/ArchiverMgr.hpp>
#include <beezer/Beezer.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/FileJoiner/FileJoinerWindow.hpp>
#include <beezer/FileSplitter/FileSplitterWindow.hpp>
#include <beezer/ImageLoader.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/LocalUtils.hpp>
#include <beezer/MainWindow.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/PrefsWindow.hpp>
#include <beezer/RecentMgr.hpp>
#include <beezer/RuleMgr.hpp>
#include <libbeezer/Shared.hpp>
#include <beezer/StartupWindow.hpp>
#include <beezer/WindowMgr.hpp>

#ifndef BEEZER_BUILD_DATE
#define BEEZER_BUILD_DATE ""
#endif



Beezer::Beezer(int argc, char** argv)
    : BApplication(K_APP_SIGNATURE, argc, argv),
      m_nWindows(0L),
      m_quitting(false)
{
    // NewGUI port: the desktop finds Beezer's desktop file, its name and icon, for its windows and
    // notifications by this ID (Wayland's app_id, X11's WM_CLASS; data/desktop); before
    // UsePlatform(), which hands it on, and the first window. The ID is a valid one (BeezerAppTest).
    (void)SetAppMetadata("Beezer", BEEZER_VERSION, BEEZER_APP_ID);
    // NewGUI port: the size Haiku's version took for screens larger than 640x480 (NewGUI has no
    // BScreen; MoveOnScreen() keeps a window on a smaller one)
    m_defaultWindowRect = gfx::Rect{0, 0, 711, 501};
    m_newWindowRect = m_defaultWindowRect;

    // Very important, critically ordered!
    InitPaths();
    InitPrefs();
    m_bitmapPool = std::make_unique<BitmapPool>();
    _glob_bitmap_pool = m_bitmapPool.get();
    m_windowMgr = std::make_unique<WindowMgr>();

    // Load preferences, recents and all that stuff
    int8 numArk = _prefs_recent.FindInt8Def(kPfNumRecentArk, 10);
    int8 numExt = _prefs_recent.FindInt8Def(kPfNumRecentExt, 5);
    m_recentMgr = std::make_unique<RecentMgr>(numArk, &_prefs_recent_archives, ritFile,
                                              _prefs_recent.FindBoolDef(kPfShowPathInRecent, false));
    m_extractMgr = std::make_unique<RecentMgr>(numExt, &_prefs_recent_extract, ritFolder, true);
    m_extractMgr->SetCommand(M_RECENT_EXTRACT_ITEM);
    m_splitFilesMgr = std::make_unique<RecentMgr>(5, &_prefs_recent_splitfiles, ritFile, true);
    m_splitDirsMgr = std::make_unique<RecentMgr>(5, &_prefs_recent_splitdirs, ritFolder, true);
    m_splitFilesMgr->SetCommand(M_RECENT_SPLIT_FILE);
    m_splitDirsMgr->SetCommand(M_RECENT_SPLIT_DIR);

    BDirectory settingsDir(m_settingsPath.c_str());
    m_ruleMgr = std::make_unique<RuleMgr>(&settingsDir, K_RULE_FILE);
}



Beezer::~Beezer()
{
    m_openFilePanel.reset();
    m_createFilePanel.reset();
    _glob_bitmap_pool = NULL;
    ClosePrefs();
}



void Beezer::ReadyToRun()
{
    if (m_nWindows == 0 && m_startupWnd.IsValid() == false && m_addOnWnd.IsValid() == false)
        ShowStartupWindow(true);
}



bool Beezer::QuitRequested()
{
    // NewGUI port: a window busy with its archive closes when its work is done; then the last
    // window's M_UNREG_WINDOW quits the application (Haiku's version quit the windows as they were)
    m_quitting = true;
    return BApplication::QuitRequested();
}



void Beezer::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_FILE_NEW:
        {
            ShowCreatePanel();
            break;
        }

        case M_CREATE_REQUESTED:
        {
            CreateArchive(message);
            break;
        }

        case M_EDIT_PREFERENCES:
        {
            if (m_prefsWnd.IsValid() == false)
            {
                auto prefsWnd = std::make_unique<PrefsWindow>();
                prefsWnd->Show();
                if (auto messenger = BLooper::Run(std::move(prefsWnd)))
                    m_prefsWnd = *messenger;
            }
            else
                (void)m_prefsWnd.SendMessage(M_SWITCH_WINDOW);
            break;
        }

        case M_CLOSE_PREFS:
        {
            m_recentMgr->SetMaxPaths(_prefs_recent.FindInt8Def(kPfNumRecentArk, 10));
            m_recentMgr->SetShowFullPath(_prefs_recent.FindBoolDef(kPfShowPathInRecent, false));
            m_extractMgr->SetMaxPaths(_prefs_recent.FindInt8Def(kPfNumRecentExt, 5));

            // Update extract path menu
            m_windowMgr->UpdateFrom(BMessenger(), BMessage(M_UPDATE_RECENT), false);
            m_windowMgr->UpdateFrom(BMessenger(), BMessage(M_UPDATE_INTERFACE), false);
            m_prefsWnd = BMessenger();
            break;
        }

        case M_TOOLS_FILE_SPLITTER:
        {
            if (m_splitWnd.IsValid() == false)
            {
                auto splitWnd = std::make_unique<FileSplitterWindow>(m_splitFilesMgr.get(), m_splitDirsMgr.get());
                splitWnd->Show();
                if (auto messenger = BLooper::Run(std::move(splitWnd)))
                    m_splitWnd = *messenger;

                // message might have the path of a file (an archive's window sends it), so pass it on
                if (message->HasString("paths"))
                    (void)m_splitWnd.SendMessage(*message);
            }
            else
                (void)m_splitWnd.SendMessage(M_SWITCH_WINDOW);
            break;
        }

        case M_LAUNCH_TRACKER_ADDON:
        {
            // QuickCreate for the files in "paths" (Haiku's Tracker add-on sent their refs)
            std::vector<std::string> paths;
            for (int32 i = 0; auto value = message->FindString("paths", i); i++)
                paths.emplace_back(*value);
            ShowAddOnWindow(paths);
            break;
        }

        case M_CLOSE_ADDON:
        {
            m_addOnWnd = BMessenger();
            if (m_nWindows == 0 && m_startupWnd.IsValid() == false)
                (void)PostMessage(kQuitRequested);
            break;
        }

        case M_CLOSE_FILE_SPLITTER:
        {
            m_splitWnd = BMessenger();
            break;
        }

        case M_TOOLS_FILE_JOINER:
        {
            if (m_joinWnd.IsValid() == false)
            {
                auto joinWnd = std::make_unique<FileJoinerWindow>(m_splitDirsMgr.get());
                joinWnd->Show();
                if (auto messenger = BLooper::Run(std::move(joinWnd)))
                    m_joinWnd = *messenger;
            }
            else
                (void)m_joinWnd.SendMessage(M_SWITCH_WINDOW);
            break;
        }

        case M_CLOSE_FILE_JOINER:
        {
            m_joinWnd = BMessenger();
            break;
        }

        case M_FILE_ABOUT:
        {
            if (m_aboutWnd.IsValid() == false)
            {
                auto aboutWnd = std::make_unique<AboutWindow>(BEEZER_BUILD_DATE);
                aboutWnd->Show();
                if (auto messenger = BLooper::Run(std::move(aboutWnd)))
                    m_aboutWnd = *messenger;
            }
            else
                (void)m_aboutWnd.SendMessage(M_SWITCH_WINDOW);
            break;
        }

        case M_CLOSE_ABOUT:
        {
            m_aboutWnd = BMessenger();
            break;
        }

        case ngui::kCancel:
        {
            // The open panel was closed without a choice, or after one
            if (m_nWindows == 0 && m_startupWnd.IsValid() == false && message->GetInt32("old_what", 0)
                != (int32)kRefsReceived)
            {
                (void)PostMessage(kQuitRequested);
            }
            break;
        }

        case M_CLOSE_STARTUP:
        {
            // Only the startup window that was shown counts; one that did not show (the
            // preferences start with the open panel) closes at once
            bool wasShown = m_startupWnd.IsValid();
            m_startupWnd = BMessenger();
            if (wasShown && m_nWindows == 0)
                (void)PostMessage(kQuitRequested);
            break;
        }

        case M_UNREG_WINDOW:
        {
            UnRegisterWindow();
            break;
        }

        case M_FILE_OPEN:
        {
            ShowOpenPanel();
            break;
        }

        case M_RECENT_ITEM:
        {
            OpenPaths(message, "refs");
            break;
        }

        case M_UPDATE_RECENT:
        {
            // Nothing to do: the startup window builds its menu when it shows it
            break;
        }

        case M_FILE_HELP: case M_PREFS_HELP: case M_ADDON_HELP:
        {
            BPath helpFilePath(m_docsPath.c_str(), "Index.html");
            BEntry helpFileEntry(helpFilePath.Path(), true);
            if (helpFileEntry.Exists() == false)
            {
                (void)BAlert::Go(std::make_unique<BAlert>("error", str(S_HELP_FILE_NOT_FOUND), str(S_OK), "", "",
                                                          BButtonWidth::AsUsual, BAlertType::Stop));
            }
            else
                OpenEntry(m_docsPath.c_str(), "Index.html", false);
            break;
        }

        default:
            BApplication::MessageReceived(message);
            break;
    }
}



void Beezer::RefsReceived(BMessage* message)
{
    // NewGUI: the paths of files in "paths" (the open panel, files dropped on the startup window)
    OpenPaths(message, "paths");
}



void Beezer::ArgvReceived(std::span<const std::string> arguments)
{
    // "--create <files>": QuickCreate, an archive of the files (Haiku's Tracker add-on)
    if (arguments.empty() == false && (arguments[0] == "--create" || arguments[0] == "-c"))
    {
        ShowAddOnWindow(std::vector<std::string>(arguments.begin() + 1, arguments.end()));
        return;
    }

    // The archives named on the command line (NewGUI passes the arguments after the program's name)
    for (size_t i = 0; i < arguments.size(); i++)
    {
        BEntry entry(arguments[i].c_str(), true);
        BPath path;
        if (entry.Exists() && entry.GetPath(&path) == B_OK)
            RegisterWindow(path.Path());
    }
}



void Beezer::ShowAddOnWindow(const std::vector<std::string>& paths)
{
    if (m_addOnWnd.IsValid())
    {
        (void)m_addOnWnd.SendMessage(M_SWITCH_WINDOW);
        return;
    }

    // The files that are there (none: the window waits for files dropped on it)
    std::vector<std::string> existing;
    for (const std::string& path : paths)
    {
        if (BEntry(path.c_str(), false).Exists())
            existing.push_back(path);
    }

    auto addOnWnd = std::make_unique<AddOnWindow>(existing);
    addOnWnd->Show();
    if (auto messenger = BLooper::Run(std::move(addOnWnd)))
        m_addOnWnd = *messenger;
}



void Beezer::OpenPaths(const BMessage* message, const char* field)
{
    for (const BFieldInfo& info : message->Fields(BTypeCode::String))
    {
        if (info.name != field)
            continue;

        for (int32 i = info.count - 1; i >= 0; i--)
        {
            auto value = message->FindString(field, i);
            if (!value)
                continue;

            BEntry entry(std::string(*value).c_str(), true);         // Traverse link
            BPath path;
            if (entry.Exists() && entry.GetPath(&path) == B_OK)
                RegisterWindow(path.Path());
        }
    }
}



BMessenger Beezer::RegisterWindow(const char* path)
{
    m_newWindowRect.OffsetBy(15, 15);
    if (m_newWindowRect.x0 - m_defaultWindowRect.x0 > 10 * 15)
        m_newWindowRect = m_defaultWindowRect;

    if (path != NULL)
    {
        // Try and locate the window that has this file open, if so activate THAT window and return
        BMessenger window = WindowForPath(path);
        if (window.IsValid())
        {
            (void)window.SendMessage(M_SWITCH_WINDOW);
            return window;
        }
    }

    return CreateWindow(path);
}



void Beezer::UnRegisterWindow()
{
    // Decrement the REAL window count, if zero quit the entire app
    if (m_nWindows > 0)
        m_nWindows--;

    // If File->Quit was used, we quit the app, otherwise when File->Close is used and if its the
    // last window, bring back the startup window (if prefs allows it or else quit)
    if (m_nWindows == 0)
    {
        if (m_quitting == false && _prefs_misc.FindBoolDef(kPfWelcomeOnQuit, true))
        {
            if (m_startupWnd.IsValid() == false)
                ShowStartupWindow(false);
        }
        else
            (void)PostMessage(kQuitRequested);
    }
}



int32 Beezer::CountMainWindows() const
{
    return (int32)m_nWindows;
}



BMessenger Beezer::WindowForPath(const char* path) const
{
    // Find a window that has the corresponding archive already open. We will try as much as possible
    // not to have 2 copies of the same archive running in 2 different windows
    auto found = m_windowPaths.find(path);
    if (found != m_windowPaths.end() && found->second.IsValid())
        return found->second;

    return BMessenger();
}



BMessenger Beezer::CreateWindow(const char* path)
{
    // Increment real window count
    m_nWindows++;

    // Close startup window (NewGUI port: Haiku's version hid it and showed it again later)
    if (m_startupWnd.IsValid())
    {
        (void)m_startupWnd.SendMessage(kQuitRequested);
        m_startupWnd = BMessenger();
    }

    auto window = std::make_unique<MainWindow>(m_newWindowRect, m_windowMgr.get(), m_recentMgr.get(),
                                               m_extractMgr.get(), m_ruleMgr.get());
    if (path)
        window->LoadSettingsFromArchive(path);
    else
        window->LoadDefaultSettings();    // in case of creating an archive

    window->MoveOnScreen();
    window->Show();
    auto messenger = BLooper::Run(std::move(window));
    if (!messenger)
    {
        m_nWindows--;
        return BMessenger();
    }

    m_windowMgr->AddWindow(*messenger, str(S_UNTITLED));
    if (path)
    {
        // NewGUI port: the window opens the archive on its own; if it cannot, it closes
        // (Haiku's version waited for its answer)
        m_windowPaths[path] = *messenger;
        BMessage msg(M_OPEN_REQUESTED);
        (void)msg.AddString(kPath, path);
        (void)messenger->SendMessage(msg);
    }

    return *messenger;
}



void Beezer::ShowStartupWindow(bool startup)
{
    auto startupWnd = std::make_unique<StartupWindow>(m_recentMgr.get(), startup);
    if (startupWnd->WantsToShow() == false)
        return;

    startupWnd->Show();
    if (auto messenger = BLooper::Run(std::move(startupWnd)))
        m_startupWnd = *messenger;
}



void Beezer::ShowOpenPanel()
{
    if (m_openFilePanel == NULL)
    {
        m_openFilePanel = std::make_unique<BFilePanel>(BFilePanelMode::Open, BMessenger(this),
                                                       _prefs_paths.GetString(kPfDefOpenPath, ""),
                                                       BNodeFlavor::File, true);
        m_openFilePanel->SetTitle(str(S_OPEN_PANEL_TITLE));
    }

    (void)m_openFilePanel->Show();
}



void Beezer::ShowCreatePanel()
{
    // NewGUI port: the system's save dialog, with a filter for each archive type; the name's
    // extension tells the type (Haiku's panel had a menu of the types, which set the extension)
    if (m_createFilePanel == NULL)
    {
        m_createFilePanel = std::make_unique<BFilePanel>(BFilePanelMode::Save, BMessenger(this),
                                                         _prefs_paths.GetString(kPfDefOpenPath, ""),
                                                         BNodeFlavor::File, false,
                                                         std::make_unique<BMessage>(M_CREATE_REQUESTED));
        m_createFilePanel->SetTitle(str(S_CREATE_PANEL_TITLE));
        m_createFilePanel->SetButtonLabel(BFilePanelButton::Default, str(S_CREATE));
        // A filter names the extension without its dot ("zip", "tar.gz"); SDL refuses "*.zip",
        // and the dialog did not open
        for (const auto& [type, extension] : ArchiveTypesAndExtensions())
            m_createFilePanel->AddFilter(type, extension.substr(extension.starts_with('.') ? 1 : 0));
    }

    // The name starts with the default type's extension
    std::string name = str(S_UNTITLED);
    (void)ArchiveTypeForNewName(name);
    m_createFilePanel->SetSaveText(name);
    (void)m_createFilePanel->Show();
}



void Beezer::CreateArchive(const BMessage* message)
{
    std::string directory(message->GetString("directory", ""));
    std::string name(message->GetString("name", ""));
    if (directory.empty() || name.empty())
        return;

    std::string type = ArchiveTypeForNewName(name);
    status_t result;
    std::unique_ptr<Archiver> ark(NewArchiver(type.c_str(), true, &result));
    if (ark == NULL || result == BZR_BINARY_MISSING)
        return;

    // The window makes its own archiver and asks for the files
    BMessenger window = RegisterWindow();
    BMessage create(M_CREATE_REQUESTED);
    (void)create.AddString("directory", directory);
    (void)create.AddString("name", name);
    (void)create.AddString(kText, type);
    (void)window.SendMessage(create);
}



void Beezer::InitPaths()
{
    // NewGUI port: the settings live in the user's settings folder (~/.config/Beezer under Linux),
    // the documentation beside the program
    BPath settingsPath;
    find_directory(B_USER_SETTINGS_DIRECTORY, &settingsPath, true);
    BDirectory settingsDir(settingsPath.Path());
    if (!settingsDir.Contains(K_SETTINGS_DIR_NAME))
        settingsDir.CreateDirectory(K_SETTINGS_DIR_NAME, NULL);

    settingsPath.Append(K_SETTINGS_DIR_NAME);
    m_settingsPath = settingsPath.Path();
    SetSettingsDirectory(m_settingsPath.c_str());

    m_docsPath = (std::filesystem::path(ImageDirectory()).parent_path() / K_DOC_DIR_NAME).string();
}



void Beezer::InitPrefs()
{
    const char* dir = m_settingsPath.c_str();
    _prefs_colors.Init(dir, K_SETTINGS_COLORS);
    _prefs_paths.Init(dir, K_SETTINGS_PATHS);
    _prefs_extract.Init(dir, K_SETTINGS_EXTRACT);
    _prefs_add.Init(dir, K_SETTINGS_ADD);
    _prefs_state.Init(dir, K_SETTINGS_STATE);
    _prefs_windows.Init(dir, K_SETTINGS_WINDOWS);
    _prefs_recent.Init(dir, K_SETTINGS_RECENT);
    _prefs_lang.Init(dir, K_SETTINGS_LANG);
    _prefs_misc.Init(dir, K_SETTINGS_MISC);
    _prefs_recent_archives.Init(dir, K_SETTINGS_RECENT_ARCHIVES);
    _prefs_recent_extract.Init(dir, K_SETTINGS_RECENT_EXTRACT);
    _prefs_interface.Init(dir, K_SETTINGS_INTERFACE);
    _prefs_recent_splitfiles.Init(dir, K_SETTINGS_RECENT_SPLIT_FILES);
    _prefs_recent_splitdirs.Init(dir, K_SETTINGS_RECENT_SPLIT_DIRS);
}



void Beezer::ClosePrefs()
{
    // NewGUI port: the settings are written here, while everything lives. Haiku's version left
    // that to the destructors of the global Preferences, after main(); on Linux they write
    // through the storage kit's statics (HaikuKits' libroot), which may be destroyed by then:
    // the settings came out of freed memory, and the program crashed or hung as it ended. Run()
    // has ended every window and looper, so nothing changes them any more.
    _prefs_colors.Close();
    _prefs_paths.Close();
    _prefs_extract.Close();
    _prefs_add.Close();
    _prefs_state.Close();
    _prefs_windows.Close();
    _prefs_recent.Close();
    _prefs_lang.Close();
    _prefs_misc.Close();
    _prefs_recent_archives.Close();
    _prefs_recent_extract.Close();
    _prefs_interface.Close();
    _prefs_recent_splitfiles.Close();
    _prefs_recent_splitdirs.Close();
}
