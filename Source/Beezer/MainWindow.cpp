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
#include <File.h>
#include <FindDirectory.h>
#include <Node.h>
#include <NodeInfo.h>
#include <OS.h>
#include <Path.h>
#include <fs_attr.h>

#include <ngui/Alert.h>
#include <ngui/AppDefs.h>
#include <ngui/Application.h>
#include <ngui/FilePanel.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/Invoker.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/LayoutUtils.h>
#include <ngui/Menu.h>
#include <ngui/MenuBar.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>
#include <ngui/MessageRunner.h>
#include <ngui/PopUpMenu.h>
#include <ngui/SeparatorItem.h>
#include <ngui/ScrollView.h>
#include <ngui/SplitView.h>
#include <ngui/TextControl.h>
#include <ngui/TextView.h>

#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>

#include <algorithm>
#include <set>

#include "AppConstants.h"
#include "Archiver.h"
#include "ArchiverMgr.h"
#include "BarberPole.h"
#include "BeezerListView.h"
#include "BevelView.h"
#include "ArkInfoWindow.h"
#include "BitmapPool.h"
#include "CommentWindow.h"
#include "FSUtils.h"
#include "HashTable.h"
#include "ImageButton.h"
#include "InfoBar.h"
#include "InputAlert.h"
#include "LangStrings.h"
#include "ListEntry.h"
#include "LocalUtils.h"
#include "LogTextView.h"
#include "LogWindow.h"
#include "MainMenu.h"
#include "MainWindow.h"
#include "MsgConstants.h"
#include "Preferences.h"
#include "PrefsFields.h"
#include "ProgressWindow.h"
#include "RecentMgr.h"
#include "RuleMgr.h"
#include "SearchWindow.h"
#include "SelectDirPanel.h"
#include "StatusWindow.h"
#include "ToolBar.h"
#include "UIConstants.h"
#include "WindowMgr.h"

extern char** environ;



namespace {


// NewGUI port: the fields and messages of the worker threads and of the questions; the threads
// know the window by its messenger
const char* const kWindowMessenger = "bzr:window";
const char* const kPaths = "paths";             // paths of files (NewGUI: UTF-8 strings)
const char* const kWhich = "which";             // the button of an alert

const uint32 M_LOG_TEXT = 'lgtx';               // a thread's line for the log
const uint32 M_VIEW_DONE = 'vwdn';              // _viewer is done
const uint32 M_OPEN_SLOW = 'opsl';              // opening takes long: show the status window
const uint32 M_ANSWER_OPEN_ERRORS = 'aoer';
const uint32 M_ANSWER_VIEW_MANY = 'avmn';
const uint32 M_ANSWER_ADD_SIZE = 'aads';
const uint32 M_ANSWER_ADD_CONFIRM = 'aacf';
const uint32 M_ANSWER_DELETE = 'adel';
const uint32 M_ANSWER_TEST = 'atst';
const uint32 M_ANSWER_FILE_DELETE = 'afdl';
const uint32 M_ANSWER_SAVE_DEFAULT = 'asdf';
const uint32 M_ANSWER_SAVE_ARCHIVE = 'asar';
const uint32 M_ANSWER_SAVE_ARK_DEFAULT = 'asad';
const uint32 M_ANSWER_SAVE_ARK_ARCHIVE = 'asaa';
const uint32 M_ANSWER_CRITICAL = 'acrt';
const uint32 M_ANSWER_DROP_ADD = 'adra';
const uint32 M_ANSWER_PASSWORD = 'apwd';
const uint32 M_ANSWER_SEARCH_ERROR = 'aser';
const uint32 M_ANSWER_NEW_FOLDER = 'anfd';
const uint32 M_ANSWER_PASSWORD_ERROR = 'apwe';


std::unique_ptr<BAlert> MakeAlert(const char* title, const char* text, const char* button1,
                                  const char* button2 = NULL, const char* button3 = NULL,
                                  BAlertType type = BAlertType::Info,
                                  BButtonSpacing spacing = BButtonSpacing::Even)
{
    return std::make_unique<BAlert>(title, text, button1, button2 != NULL ? button2 : "",
                                    button3 != NULL ? button3 : "", BButtonWidth::AsUsual, spacing, type);
}


int32 CountValues(const BMessage& message, const char* name)
{
    for (const BFieldInfo& info : message.Fields())
    {
        if (info.name == name)
            return info.count;
    }
    return 0;
}


BString StringAt(const BMessage& message, const char* name, int32 index)
{
    auto value = message.FindString(name, index);
    return value.has_value() ? BString(std::string(*value).c_str()) : BString();
}


BString LeafOf(const char* path)
{
    BPath bufPath(path);
    return BString(bufPath.Leaf() != NULL ? bufPath.Leaf() : "");
}


// Moves a file or folder to the desktop's trash (gio, as the file managers do); false if that
// failed
bool MoveToTrash(const char* path)
{
    const char* argv[] = {"gio", "trash", path, NULL};
    pid_t pid = -1;
    if (posix_spawnp(&pid, "gio", NULL, NULL, const_cast<char**>(argv), environ) != 0)
        return false;

    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
        ;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}


} // namespace



// --- Inherited Hooks ---

MainWindow::MainWindow(gfx::Rect frame, WindowMgr* windowMgr, RecentMgr* recentMgr,
                       RecentMgr* extractMgr, RuleMgr* ruleMgr)
    : BWindow(frame, str(S_UNTITLED), BWindowLook::Titled, BWindowFeel::Normal, {}),
      m_mainMenu(NULL),
      m_toolBar(NULL),
      m_infoBar(NULL),
      m_splitView(NULL),
      m_outputBackView(NULL),
      m_logTextView(NULL),
      m_listView(NULL),
      m_archiver(NULL),
      m_logHidden(false),
      m_badArchive(false),
      m_createMode(false),
      m_addStarted(false),
      m_opening(false),
      m_quitWhenDone(false),
      m_tempDir(NULL),
      m_fileList(NULL),
      m_dirList(NULL),
      m_windowMgr(windowMgr),
      m_recentMgr(recentMgr),
      m_extractMgr(extractMgr),
      m_ruleMgr(ruleMgr),
      m_archiveSize(0),
      m_toolBarHeight(0),
      m_infoBarHeight(0),
      m_runningThreads(0),
      m_publicThreadCancel(false),
      m_addIndex(0),
      m_addSkipped(0),
      m_addIntoFolder(false),
      m_dragCount(0)
{
    // NewGUI port: the views are placed by a layout, from top to bottom: the menu, the tool bar,
    // the info bar and the split view with the list and the log (the order of construction is
    // still the one Haiku's version needed)
    auto mainMenu = std::make_unique<MainMenu>(Bounds());
    m_mainMenu = mainMenu.get();
    AddToolBar();
    AddInfoBar();
    AddListView();
    AddLogTextView();

    auto splitView = std::make_unique<BSplitView>(BOrientation::Vertical, 0);
    m_splitView = splitView.get();
    m_splitView->SetViewColor(K_BACKGROUND_COLOR);
    m_splitView->SetSplitterSize(8);
    BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
        .Add(std::move(mainMenu))
        .Add(std::unique_ptr<BView>(m_toolBar))
        .Add(std::unique_ptr<BView>(m_infoBar))
        .Add(std::move(splitView));
    m_splitView->AddChild(std::unique_ptr<BView>(m_listView), 62);
    m_splitView->AddChild(std::unique_ptr<BView>(m_outputBackView), 38);
    m_splitView->SetCollapsible(0, false);
    m_splitView->SetCollapsible(1, true);
    m_logTextView->SetContextMenu(m_mainMenu->m_logContextMenu.get());
    m_listView->SetDragHandler([this](gfx::Point where) { return DragSelection(where); });

    // Disable things we need to like toolbar commands etc.
    UpdateFileSelectNeeders(false);
    UpdateSelectNeeders(false);
    UpdateValidArchiveNeeders(false);
    UpdateListItemNeeders(false);

    // NewGUI port: commands whose windows are not ported yet
    for (uint32 command : {M_EDIT_PREFERENCES})
    {
        if (BMenuItem* item = m_mainMenu->FindItem(command))
            item->SetEnabled(false);
    }
    for (int32 i = 0; i < m_mainMenu->m_toolsMenu->CountItems(); i++)
        m_mainMenu->m_toolsMenu->ItemAt(i)->SetEnabled(false);

    // Center window on-screen if its the first window
    if (m_windowMgr->CountWindows() == 0)
        CenterOnScreen();

    // Constrain the width and height of the window
    SetSizeLimits(m_toolBar->InnerFrame().x1 - 2, kSizeUnlimited,
                  m_mainMenu->Frame().Height() + m_toolBarHeight + 157, kSizeUnlimited);
    m_listView->MakeFocus(true);
}



MainWindow::~MainWindow()
{
    // Save interface state to archive if prefs allows it and it actually is an archive
    if (m_archiver && _prefs_state.FindBoolDef(kPfStoreUI, false) == true)
        SaveSettingsToArchive(NULL);
    else if (m_archiver && m_cachedUIState)    // In case the attrs are blown away by add-on after an add/delete
        SaveSettingsToArchive(m_cachedUIState.get());

    // Save archiver settings if needed
    if (m_archiver && _prefs_state.FindBoolDef(kPfStoreArk, false) == true)
        SaveArchiverToArchive(NULL);
    else if (m_archiver && m_cachedArkState)    // In case the attrs are blown away by add-on after an add/delete
        SaveArchiverToArchive(m_cachedArkState.get());

    if (m_progressWnd.IsValid())
        (void)m_progressWnd.SendMessage(M_STOP_OPERATION);
    if (m_statusWnd.IsValid())
        (void)m_statusWnd.SendMessage(M_CLOSE);
    if (m_searchWnd.IsValid())
        (void)m_searchWnd.SendMessage(kQuitRequested);

    // The search settings of the last search stay for the next window
    if (m_searchSettingsMsg && _prefs_windows.FindBoolDef(kPfSearchWnd, false))
    {
        (void)_prefs_windows.RemoveName(kPfSearchWndFrame);
        (void)_prefs_windows.AddMessage(kPfSearchWndFrame, *m_searchSettingsMsg);
    }

    // NewGUI port: the list owns the entries in it; those the archiver made that never got into
    // the list are deleted here (Haiku's version leaked them)
    if (m_fileList != NULL && m_dirList != NULL)
    {
        for (BList* list : {m_fileList, m_dirList})
        {
            for (int32 i = 0; i < list->CountItems(); i++)
            {
                ListEntry* entry = ((HashEntry*)list->ItemAtFast(i))->m_clvItem;
                if (entry != NULL && entry->m_added == false)
                    delete entry;
            }
        }
    }

    // The rows are destroyed with the window's views; the archiver's table only points to them
    delete m_archiver;
    m_archiver = NULL;

    UpdateWindowManager(true);
    (void)AppMessenger().SendMessage(M_UNREG_WINDOW);

    // Do it in the destructor so that when LARGE temp dir exists, the window will appear closed
    // but (Deskbar entry will remain) we will clean up after that
    if (m_tempDir)
    {
        RemoveDirectory(m_tempDir);
        delete m_tempDir;
    }
}



bool MainWindow::QuitRequested()
{
    // NewGUI port: a worker thread uses the archiver and tells the window when it is done, so the
    // window stays until then: the threads are cancelled and the window closes after them
    if (m_runningThreads > 0 || m_opening)
    {
        m_quitWhenDone = true;
        m_publicThreadCancel = true;
        if (m_progressWnd.IsValid())
            (void)m_progressWnd.SendMessage(M_STOP_OPERATION);
        if (m_statusWnd.IsValid())
            (void)m_statusWnd.SendMessage(M_STOP_OPERATION);
        return false;
    }

    return BWindow::QuitRequested();
}



const char* MainWindow::ArchivePath() const
{
    return m_archivePath.Path() != NULL ? m_archivePath.Path() : "";
}



BeezerListView* MainWindow::ListView() const
{
    return m_listView;
}



LogTextView* MainWindow::LogView() const
{
    return m_logTextView;
}



bool MainWindow::IsBusy() const
{
    return m_runningThreads > 0 || m_opening;
}



void MainWindow::StartThread(thread_func function, const char* name, BMessage* data)
{
    (void)data->AddMessenger(kWindowMessenger, BMessenger(this));
    thread_id thread = spawn_thread(function, name, B_NORMAL_PRIORITY, (void*)data);
    if (thread < 0)
    {
        delete data;
        return;
    }
    m_runningThreads++;
    resume_thread(thread);
}



bool MainWindow::ThreadFinished()
{
    // Called with each thread's last message; true if the window goes on (it closes if it was
    // asked to while the thread ran)
    if (m_runningThreads > 0)
        m_runningThreads--;
    if (m_quitWhenDone && m_runningThreads == 0 && m_opening == false)
    {
        (void)PostMessage(kQuitRequested);
        return false;
    }
    return true;
}



void MainWindow::Ask(std::unique_ptr<BAlert> alert, uint32 answerCommand, const BMessage* context)
{
    // NewGUI port: the alert does not wait; its answer comes as answerCommand with the button in
    // "which" (and the fields of context)
    auto answer = std::make_unique<BMessage>(context != NULL ? *context : BMessage());
    answer->what = answerCommand;
    (void)BAlert::Go(std::move(alert), std::make_unique<BInvoker>(std::move(answer), BMessenger(this)));
}



void MainWindow::Tell(std::unique_ptr<BAlert> alert) const
{
    (void)BAlert::Go(std::move(alert));
}



void MainWindow::Log(const char* text, bool newLine, bool capitalize, bool trim) const
{
    m_logTextView->AddText(text, newLine, capitalize, trim);
}



void MainWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_ADD_FOLDERS:
        {
            int32 i, totalItems;
            if (message->HasInt32("start_index") == false)
            {
                i = 0L;
                m_archiver->FillLists();
                m_archiver->GetLists(m_fileList, m_dirList);
            }
            else
                i = message->GetInt32("start_index", 0);

            i = AddFoldersFromList(i, &totalItems);

            // Bug-fix it should be < not <= -Bug was found when opening BeIDE.zip
            if (i < totalItems)
            {
                (void)message->SetInt32("start_index", i);
                (void)PostMessage(*message);
            }
            else
                (void)PostMessage(M_ADD_ITEMS);
            break;
        }

        case M_ADD_ITEMS:
        {
            int32 totalItems;
            int32 i = message->GetInt32("start_index", 0);
            i = AddItemsFromList(i, &totalItems);

            // Check if all items have been added
            if (i < totalItems)
            {
                (void)message->SetInt32("start_index", i);
                (void)PostMessage(*message);
            }
            else
            {
                // Calculate the total size of the archive
                for (int32 j = 0; j < totalItems; j++)
                {
                    ListEntry* item = ((HashEntry*)m_fileList->ItemAtFast(j))->m_clvItem;
                    if (item)
                        m_archiveSize += item->m_length;
                }

                m_infoBar->UpdateFilesDisplay(0L, totalItems + m_dirList->CountItems(), true);
                m_infoBar->UpdateBytesDisplay(0L, m_archiveSize, true);
                SetBusyState(false);
                (void)PostMessage(M_OPEN_FINISHED);
            }
            break;
        }

        case M_BROADCAST_STATUS:
        {
            // Called from WindowMgr when some other windows modified
            UpdateWindowsMenu();
            break;
        }

        case M_UPDATE_RECENT:
        {
            // Called from WindowMgr (see OpenArchivePartTwo) when some file has been opened
            // and we need to add it to our recent file list or when Preferences window is closed
            UpdateRecentMenu();
            if (m_archiver)
                UpdateExtractMenu();
            break;
        }

        case M_UPDATE_INTERFACE:
        {
            // Called from the application when prefs are closed
            m_toolBar->Redraw();
            m_infoBar->Redraw();
            UpdateListView();
            break;
        }

        case M_SWITCH_WINDOW:
        {
            // NewGUI port: the item of the windows menu is sent to the window to activate
            Activate(true);
            break;
        }

        case M_OPEN_REQUESTED:
        {
            // Open file notifications come here from the application
            BString path = StringAt(*message, kPath, 0);
            if (path.Length() == 0)
                break;

            m_archivePath.SetTo(path.String());
            m_archiveEntry.SetTo(path.String());
            m_archiveEntry.GetRef(&m_archiveRef);
            SetTitle(m_archivePath.Leaf());
            OpenArchive();
            if (m_archiver == NULL)
            {
                // NewGUI port: the application learns of the failed open from M_UNREG_WINDOW
                (void)PostMessage(kQuitRequested);
            }
            break;
        }

        case M_CREATE_REQUESTED:
        {
            // A new archive (from the application): the archiver of its type, then the files to
            // add; the archive comes into being with them
            if (m_archiver != NULL)
                break;

            status_t result;
            BString type = StringAt(*message, kText, 0);
            m_archiver = NewArchiver(type.String(), false, &result);
            if (m_archiver == NULL)
            {
                (void)PostMessage(kQuitRequested);
                break;
            }

            m_createMode = true;
            BPath path(StringAt(*message, "directory", 0).String(), StringAt(*message, "name", 0).String());
            m_archivePath = path;
            m_archiveEntry.SetTo(m_archivePath.Path());
            m_archiveEntry.GetRef(&m_archiveRef);
            SetTitle(m_archivePath.Leaf());
            UpdateWindowManager();
            InitArchiver();
            (void)PostMessage(M_ACTIONS_ADD);
            break;
        }

        case M_OPEN_SLOW:
        {
            // Opening takes long: show the status window, which keeps the window from closing
            // under the thread (Haiku's version polled the thread for 1.6 seconds)
            if (m_opening && m_openStatusWnd)
            {
                m_openStatusWnd->Show();
                if (auto messenger = BLooper::Run(std::move(m_openStatusWnd)))
                    m_statusWnd = *messenger;
            }
            m_openStatusWnd.reset();
            break;
        }

        case M_OPEN_PART_TWO:
        {
            m_opening = false;
            if (ThreadFinished() == false)
                break;
            OpenArchivePartTwo(message->GetInt32(kResult, BZR_DONE));
            (void)PostMessage(M_ADD_FOLDERS);
            break;
        }

        case M_OPEN_FINISHED:
        {
            // Output that an error occurred while reading the archive
            if (m_badArchive == true)
            {
                // Mimetypes are correct but archive is corrupted/buggy
                BMessage* msg = m_archiver->ErrorMessage();
                if (msg->HasString(kErrorString))
                {
                    Log(str(S_LOADING_ERROR), false, false, false);
                    auto errAlert = MakeAlert("Error", str(S_VIEW_ERRORS_NOW), str(S_VIEW_ERROR), str(S_CANCEL),
                                              NULL, BAlertType::Stop);
                    errAlert->SetShortcut(1L, keys::kEscape);
                    Ask(std::move(errAlert), M_ANSWER_OPEN_ERRORS);
                }
            }
            else
                Log(str(S_LOADING_DONE), false, false, false);

            if (m_archiver->SupportsPassword() && m_archiver->PasswordRequired())
                Log(str(S_PASSWORD_FOUND), true, false, false);

            ActivateUIForValidArchive();

            // NewGUI port: the window shows the comment itself (Haiku's application asked it to
            // after the open)
            if (_prefs_misc.FindBoolDef(kPfShowCommentOnOpen, true))
                EditComment(true);
            break;
        }

        case M_ANSWER_OPEN_ERRORS:
        {
            if (message->GetInt32(kWhich, -1) == 0L)
            {
                BString errWindowTitle = str(S_ERRORS_AND_WARNINGS);
                errWindowTitle << Title().c_str();
                BString errString = StringAt(*m_archiver->ErrorMessage(), kErrorString, 0);
                auto logWindow = std::make_unique<LogWindow>(BMessenger(this), errWindowTitle.String(),
                                                             errString.String());
                logWindow->Show();
                (void)BLooper::Run(std::move(logWindow));
            }
            break;
        }

        case M_ACTIONS_TEST:
        {
            TestArchive();
            break;
        }

        case M_TEST_DONE:
        {
            if (ThreadFinished())
                TestDone(message);
            break;
        }

        case M_ANSWER_TEST:
        {
            if (message->GetInt32(kWhich, -1) == 0L)
            {
                status_t result = message->GetInt32(kResult, BZR_DONE);
                BString title = (result == BZR_ERRSTREAM_FOUND ? str(S_ERRORS_AND_WARNINGS) : str(S_TEST_RESULTS));
                title << Title().c_str();
                BString testResult = StringAt(*message, kText, 0);
                auto logWindow = std::make_unique<LogWindow>(BMessenger(this), title.String(), testResult.String());
                logWindow->Show();
                (void)BLooper::Run(std::move(logWindow));
            }
            break;
        }

        case M_DELETE_DONE:
        {
            if (ThreadFinished())
                DeleteDone(message);
            break;
        }

        case M_TOGGLE_TOOLBAR:
        {
            // User chose this menu item to show/hide the toolbar
            ToggleToolBar();
            break;
        }

        case M_TOGGLE_INFOBAR:
        {
            // User chose this menu item to show/hide the infobar
            ToggleInfoBar();
            break;
        }

        case M_TOGGLE_LOG:
        {
            ToggleActionLog();
            break;
        }

        case M_TOOLBAR_TOGGLED: case M_INFOBAR_TOGGLED:
        {
            // User has hidden/unhidden the toolbar/infobar object which has sent us this message
            BarToggled(message);
            break;
        }

        case M_SELECTION_CHANGED:
        {
            UpdateUIAsPerSelection();
            UpdateInfoBar(message->GetInt32(kCount, 0), message->GetInt64(kBytes, 0));
            break;
        }

        case M_ENTER: case M_ACTIONS_VIEW: case M_ACTIONS_OPEN_WITH:
        {
            if (m_archiver == NULL)
                break;

            bool isSuper = message->GetBool(kSuperItem, false);
            if (isSuper == true && message->what == M_ENTER)
                break;

            BMessage viewMsg(message->what != M_ENTER ? message->what : M_ACTIONS_VIEW);
            int32 fileCount = 0L;
            for (ListEntry* selEntry : m_listView->Selection())
            {
                if (!selEntry->IsSuperItem())
                {
                    (void)viewMsg.AddString(kPath, selEntry->m_fullPath.String());
                    fileCount++;
                }
            }

            if (fileCount == 0)
                break;

            if (fileCount > 10)
            {
                BString confirmStr;
                confirmStr.SetToFormat(str(S_MANY_FILES_TO_VIEW), (int)fileCount);
                auto confirmAlert = MakeAlert("confirm", confirmStr.String(), str(S_YES_VIEW), str(S_NO), NULL,
                                              BAlertType::Warning);
                confirmAlert->SetShortcut(1, keys::kEscape);
                (void)viewMsg.AddInt32("bzr:what", (int32)viewMsg.what);
                Ask(std::move(confirmAlert), M_ANSWER_VIEW_MANY, &viewMsg);
                break;
            }

            ViewFiles(viewMsg.what, viewMsg);
            break;
        }

        case M_ANSWER_VIEW_MANY:
        {
            if (message->GetInt32(kWhich, 1) == 0)
                ViewFiles(message->GetInt32("bzr:what", M_ACTIONS_VIEW), *message);
            break;
        }

        case M_LOG_TEXT:
        {
            // A line from a thread
            Log(std::string(message->GetString(kText, "")).c_str(), message->GetBool("new_line", true),
                false, false);
            break;
        }

        case M_VIEW_DONE:
        {
            if (ThreadFinished() == false)
                break;
            if (message->GetInt32(kResult, BZR_DONE) == BZR_PASSWORD_ERROR)
                ExtractDone(message);
            break;
        }

        case M_ACTIONS_EXTRACT:
        {
            // Get the extract path from prefs, if none call M_ACTIONS_EXTRACT_TO
            BString extractDirPath;
            if (_prefs_paths.HasBool(kPfUseArkDir))
            {
                if (_prefs_paths.GetBool(kPfUseArkDir, false) == true)
                {
                    BPath arkDirPath;
                    m_archivePath.GetParent(&arkDirPath);
                    extractDirPath = arkDirPath.Path();
                }
                else
                    extractDirPath = std::string(_prefs_paths.GetString(kPfDefExtractPath, "")).c_str();
            }

            if (extractDirPath.Length() == 0)
            {
                (void)PostMessage(M_ACTIONS_EXTRACT_TO);
                break;
            }

            if (IsExtractPathValid(extractDirPath.String(), true) == false)
                break;

            BMessage extractMsg(M_EXTRACT_TO);
            (void)extractMsg.AddString(kPaths, extractDirPath.String());
            (void)extractMsg.AddBool(kDynamic, true);     // Prevent this path from being added to recent paths
            (void)PostMessage(extractMsg);
            break;
        }

        case M_ACTIONS_EXTRACT_TO: case M_ACTIONS_EXTRACT_SELECTED:
        {
            ShowExtractPanel(message->what);
            break;
        }

        case M_RECENT_EXTRACT_ITEM:
        {
            // NewGUI port: the item has its path (kPath) and whether it extracts all (kAllFiles),
            // Haiku's version looked at the item's label and its menu
            BString path = StringAt(*message, kPath, 0);
            bool allFiles = message->GetBool(kAllFiles, true);
            if (path.Length() == 0 || IsExtractPathValid(path.String(), true) == false)
                break;

            BMessage extractMsg(allFiles ? M_EXTRACT_TO : M_EXTRACT_SELECTED_TO);
            (void)extractMsg.AddString(kPaths, path.String());
            if (message->HasBool(kDynamic))
                (void)extractMsg.AddBool(kDynamic, true);     // This prevents adding this to recent extract paths
            (void)PostMessage(extractMsg);
            break;
        }

        case M_EXTRACT_TO: case M_EXTRACT_SELECTED_TO:
        {
            BString path = StringAt(*message, kPaths, 0);
            if (path.Length() == 0)
                break;

            bool allFiles = message->what == M_EXTRACT_TO ? true : false;
            if (message->HasBool(kDynamic) == false)
            {
                m_extractMgr->AddPath(path.String());
                UpdateExtractMenu();
                m_windowMgr->UpdateFrom(BMessenger(this), BMessage(M_UPDATE_RECENT), true);
            }

            ExtractArchive(path.String(), allFiles);
            break;
        }

        case M_EXTRACT_DONE:
        {
            if (ThreadFinished())
                ExtractDone(message);
            break;
        }

        case M_ACTIONS_ADD:
        {
            if (m_archiver == NULL || (CanAddFiles() == false && m_createMode == false))
                break;

            if (CanWriteArchive() == false)
                break;

            // NOTE: do NOT add check here to see if the archive exists or not because it need not
            // (eg: while creating archives)    -- bugfix 0.05
            m_addStarted = false;
            ShowAddPanel();
            break;
        }

        case ngui::kCancel:
        {
            if ((uint32)message->GetInt32("old_what", 0) == M_ADD && m_createMode == true && m_addStarted == false)
                (void)PostMessage(M_FILE_CLOSE);
            break;
        }

        case M_ADD:
        {
            m_addStarted = true;
            if (m_archiver == NULL || CountValues(*message, kPaths) == 0 || m_runningThreads > 0)
                break;

            // Entries dragged out of this archive are not added to it again
            if (message->GetString(kDragArchive, "") == std::string_view(ArchivePath()))
                break;

            if (CanWriteArchive() == false)
                break;

            if (CanAddFiles() == false && m_createMode == false)
                break;

            // While this thread counts the directories and files sizes in message, we setup a blocker-status
            // window so that it shows barber pole PLUS blocks our MainWindow preventing the user from
            // doing other operations (2-in-1) ! Plus user can cancel the operation - (3-in-1) !! Yay!
            m_publicThreadCancel = false;
            auto statusWnd = std::make_unique<StatusWindow>(str(S_PREPARING_FOR_ADD), BMessenger(this),
                                                            str(S_GATHERING_INFO), &m_publicThreadCancel);
            statusWnd->Show();
            if (auto messenger = BLooper::Run(std::move(statusWnd)))
                m_statusWnd = *messenger;

            BMessage* countMsg = new BMessage(*message);
            (void)countMsg->AddPointer(::kCancel, (void*)(&m_publicThreadCancel));
            (void)countMsg->AddMessenger(kStatusPtr, m_statusWnd);
            StartThread(_counter, "_counter", countMsg);
            break;
        }

        case M_COUNT_COMPLETE:
        {
            if (ThreadFinished())
                CountComplete(message);
            break;
        }

        case kSimpleData:
        {
            // Files dropped on the window, not on the list: added at the top
            if (message->WasDropped() && message->HasString(kPaths))
            {
                BMessage add(*message);
                add.what = M_ADD;
                (void)add.SetString(kDropFolder, "");
                (void)PostMessage(add);
            }
            break;
        }

        case M_ANSWER_DROP_ADD:
        {
            if (message->GetInt32(kWhich, 1) == 0)
                CheckAddSize();
            else
                m_addMessage.reset();
            break;
        }

        case M_ANSWER_ADD_SIZE:
        {
            if (message->GetInt32(kWhich, 1) == 1)
            {
                m_addMessage.reset();
                if (m_createMode == true)
                    (void)PostMessage(M_FILE_CLOSE);
                break;
            }
            PrepareAdd();
            break;
        }

        case M_ANSWER_ADD_CONFIRM:
        {
            ConfirmAddAnswer(message->GetInt32(kWhich, 0));
            break;
        }

        case M_READY_TO_ADD:
        {
            // From _copier, or directly from StartAdd() when the files are added at the top
            if (message->GetBool("bzr:direct", false) == false && ThreadFinished() == false)
                break;

            status_t result = message->GetInt32(kResult, BZR_DONE);
            if (result == BZR_CANCEL)
            {
                Log(str(S_COPYING_CANCELLED), false, false, false);
                break;
            }

            if (result != (int32)M_SKIPPED)
                Log(str(S_COPYING_DONE), false, false, false);

            BMessage* addMsg = new BMessage(*message);
            addMsg->what = M_ACTIONS_ADD;
            (void)addMsg->SetString(kProgressAction, str(S_ADDING));
            (void)addMsg->SetString(kPreparing, str(S_PREPARING_FOR_ADD));
            (void)addMsg->RemoveName(kProgressMessenger);
            (void)addMsg->RemoveName(::kCancel);
            (void)addMsg->RemoveName(kWindowMessenger);

            volatile bool* cancel = NULL;
            auto progressWnd = std::make_unique<ProgressWindow>(BMessenger(this), addMsg, cancel);
            progressWnd->Show();
            if (auto messenger = BLooper::Run(std::move(progressWnd)))
                m_progressWnd = *messenger;

            (void)addMsg->AddPointer(kArchiverPtr, (void*)m_archiver);
            (void)addMsg->AddMessenger(kProgressMessenger, m_progressWnd);
            (void)addMsg->AddPointer(::kCancel, (void*)cancel);
            (void)addMsg->SetBool(kCreateMode, m_createMode);
            (void)addMsg->SetString("bzr:archive_path", ArchivePath());
            if (m_createMode == true)
                m_archiveEntry.Remove();    // Overwrite existing file if any

            SetTitle(m_archivePath.Leaf());
            Log(str(S_ADDING), true, false, false);
            Log(" ", false, false, false);
            StartThread(_adder, "_adder", addMsg);
            break;
        }

        case M_ADD_DONE:
        {
            // From _adder, or directly from CreateFolder()
            if (message->GetBool("bzr:direct", false) == false && ThreadFinished() == false)
                break;

            int32 result = message->GetInt32(kResult, BZR_DONE);
            if (result == BZR_CANCEL_ARCHIVER)
            {
                Ask(MakeAlert("Error", str(S_CRITICAL_ERROR), str(S_OK), NULL, NULL, BAlertType::Stop),
                    M_ANSWER_CRITICAL);
                break;
            }
            else if (result == BZR_NOT_SUPPORTED)
            {
                ShowOpNotSupported();
                break;
            }
            else if (result != BZR_DONE)
            {
                Log(str(S_LOADING_ERROR), false, false, false);
                if (m_archiver->CanPartiallyOpen() == false)
                    break;
            }

            BMessage addedFiles = message->FindMessage(kFileList).value_or(BMessage());
            if (m_createMode)
            {
                // the archive exists now
                m_archiveEntry.SetTo(ArchivePath());
                m_archiveEntry.GetRef(&m_archiveRef);
            }
            SetBusyState(true);
            EmptyListViewIfNeeded();
            m_archiver->Open(&m_archiveRef, &addedFiles);
            (void)PostMessage(M_ADD_FOLDERS_LIST);
            break;
        }

        case M_ANSWER_CRITICAL:
        {
            (void)PostMessage(M_FILE_CLOSE);
            break;
        }

        case M_ADD_FOLDERS_LIST:
        {
            int32 i;
            if (message->HasInt32("start_index") == false)
            {
                i = 0L;
                m_archiver->FillLists(&m_addedFileList, &m_addedDirList);
                if (m_createMode == true)
                    m_archiver->GetLists(m_fileList, m_dirList);
            }
            else
                i = message->GetInt32("start_index", 0);

            i = AddFoldersFromList(&m_addedDirList, i);
            if (i < m_addedDirList.CountItems())
            {
                (void)message->SetInt32("start_index", i);
                (void)PostMessage(*message);
            }
            else
                (void)PostMessage(M_ADD_ITEMS_LIST);
            break;
        }

        case M_ADD_ITEMS_LIST:
        {
            int32 i = message->GetInt32("start_index", 0);
            i = AddItemsFromList(&m_addedFileList, i);

            // Check if all items have been added
            if (i < m_addedFileList.CountItems())
            {
                (void)message->SetInt32("start_index", i);
                (void)PostMessage(*message);
            }
            else
            {
                // Calculate the total size of the archive (NewGUI port: the lists hold hash entries,
                // Haiku's version read them as list entries here)
                for (int32 j = 0; j < m_addedFileList.CountItems(); j++)
                {
                    ListEntry* item = ((HashEntry*)m_addedFileList.ItemAtFast(j))->m_clvItem;
                    if (item)
                        m_archiveSize += item->m_length;
                }

                m_addedFileList.MakeEmpty();
                m_addedDirList.MakeEmpty();
                m_infoBar->UpdateFilesDisplay(0L, m_fileList->CountItems() + m_dirList->CountItems(), true);
                m_infoBar->UpdateBytesDisplay(0L, m_archiveSize, true);
                SetBusyState(false);
                Log(str(S_ADDING_DONE), false, false, false);
                if (m_createMode == true)
                {
                    ActivateUIForValidArchive();

                    // Now update the window manager and recent file manager, now that creation is over
                    UpdateNewWindow();
                    m_createMode = false;
                }
            }
            break;
        }

        case M_ACTIONS_DELETE:
        {
            DeleteFilesFromArchive();
            break;
        }

        case M_ANSWER_DELETE:
        {
            if (message->GetInt32(kWhich, 1) == 0 && m_pendingDelete)
                StartDelete();
            else
                CancelDelete();
            break;
        }

        case M_FILE_NEW: case M_FILE_OPEN: case M_FILE_ABOUT:
        case M_EDIT_PREFERENCES: case M_FILE_HELP:
        {
            (void)AppMessenger().SendMessage(*message);
            break;
        }

        case M_TOOLS_FILE_SPLITTER: case M_TOOLS_FILE_JOINER:
        {
            BMessage toolMsg(*message);
            (void)toolMsg.AddString(kPaths, ArchivePath());
            (void)AppMessenger().SendMessage(toolMsg);
            break;
        }

        case M_FILE_QUIT:
        {
            (void)AppMessenger().SendMessage(kQuitRequested);
            break;
        }

        case M_FILE_CLOSE:
        {
            (void)PostMessage(kQuitRequested);
            break;
        }

        case M_ACTIONS_COMMENT:
        {
            EditComment(message->GetBool(kFailOnNull, false));
            break;
        }

        case M_SAVE_COMMENT:
        {
            if (m_archiver == NULL || m_runningThreads > 0)
                break;

            if (m_archiveEntry.Exists() == false)
            {
                ShowArkPathError();
                break;
            }

            if (CanWriteArchive() == false)
                break;

            // NewGUI port: the archiver writes it here at once (Haiku's version showed a status
            // window meanwhile, which could not draw while the window's thread was busy)
            std::string comment(message->GetString(kCommentContent, ""));
            Log(str(S_SETTING_COMMENT), true, false, false);
            m_archiver->SetComment(comment.data(), MakeTempDirectory());
            break;
        }

        case M_FILE_ARCHIVE_INFO:
        {
            if (m_archiver == NULL)
                break;

            auto infoWnd = std::make_unique<ArkInfoWindow>(BMessenger(this), m_archiver, &m_archiveEntry);
            if (infoWnd->IsValid() == false)
            {
                Tell(MakeAlert("error", str(S_ARCHIVE_MISSING), str(S_OK), NULL, NULL, BAlertType::Stop));
                break;
            }
            infoWnd->Show();
            (void)BLooper::Run(std::move(infoWnd));
            break;
        }

        case M_FILE_PASSWORD:
        {
            if (!m_archiver)
                break;

            auto passwordAlert = std::make_unique<InputAlert>(str(S_PASSWORD_REQUEST), str(S_PASSWORD_PROMPT),
                                                              m_archiver->Password().String(), true, "Cancel",
                                                              "Clear", "OK", BMessenger(this),
                                                              std::make_unique<BMessage>(M_ANSWER_PASSWORD));
            passwordAlert->Show();
            (void)BLooper::Run(std::move(passwordAlert));
            break;
        }

        case M_ANSWER_PASSWORD:
        {
            if (!m_archiver)
                break;

            int32 buttonIndex = message->GetInt32(kButtonIndex, 0);
            if (buttonIndex == 2L)
                m_archiver->SetPassword(std::string(message->GetString(kInputText, "")).c_str());
            if (buttonIndex == 1L)
                m_archiver->SetPassword("");
            break;
        }

        case M_ANSWER_PASSWORD_ERROR:
        {
            if (message->GetInt32(kWhich, 0) == 1L)
                (void)PostMessage(M_FILE_PASSWORD);
            break;
        }

        case M_ACTIONS_CREATE_FOLDER:
        {
            AddNewFolder();
            break;
        }

        case M_ANSWER_NEW_FOLDER:
        {
            if (message->GetInt32(kButtonIndex, 0) == 1L)
                CreateFolder(message);
            break;
        }

        case M_ACTIONS_SEARCH_ARCHIVE:
        {
            if (m_archiver == NULL)
                break;

            if (m_searchWnd.IsValid())
            {
                (void)m_searchWnd.SendMessage(M_SWITCH_WINDOW);
                break;
            }

            if (m_searchSettingsMsg == NULL && _prefs_windows.FindBoolDef(kPfSearchWnd, false))
            {
                if (auto saved = _prefs_windows.FindMessage(kPfSearchWndFrame))
                    m_searchSettingsMsg = std::make_unique<BMessage>(*saved);
            }

            auto searchWnd = std::make_unique<SearchWindow>(BMessenger(this), m_searchSettingsMsg.get(),
                                                            m_archivePath.Leaf(), SearchableColumns());
            searchWnd->Show();
            if (auto messenger = BLooper::Run(std::move(searchWnd)))
                m_searchWnd = *messenger;
            break;
        }

        case M_SEARCH_CLOSED:
        {
            // Cache the search settings so we can pass it to the SearchWindow next time
            m_searchSettingsMsg = std::make_unique<BMessage>(*message);
            m_searchWnd = BMessenger();
            break;
        }

        case M_SEARCH:
        {
            Search(message);
            break;
        }

        case M_ANSWER_SEARCH_ERROR:
        {
            if (m_searchWnd.IsValid() == false)
                (void)PostMessage(M_ACTIONS_SEARCH_ARCHIVE);
            break;
        }

        case M_LOG_CONTEXT_COPY:
        {
            m_logTextView->Copy();
            break;
        }

        case M_EDIT_COPY:
        {
            if (m_logTextView->IsFocus() == true)
                (void)PostMessage(M_LOG_CONTEXT_COPY);
            else
                (void)PostMessage(M_CONTEXT_COPY);
            break;
        }

        case M_GOT_FOCUS:
        {
            // Handle focus changed and selection
            if (m_listView->IsFocus() == true || m_listView->ScrollView()->IsFocus() == true)
                UpdateFocusNeeders(m_listView->HasSelection());
            else if (m_logTextView->IsFocus() == true)    // Because the menu can have focus too
                UpdateFocusNeeders(true);
            break;
        }

        case M_CONTEXT_COPY:
        {
            m_listView->CopyToClipboard(';');
            break;
        }

        case M_EDIT_SELECT_ALL: m_listView->SendSelectionMessage(true); m_listView->SelectAll(); break;
        case M_EDIT_SELECT_ALL_DIRS: m_listView->SendSelectionMessage(true); m_listView->SelectAllEx(true); break;
        case M_EDIT_SELECT_ALL_FILES: m_listView->SendSelectionMessage(true); m_listView->SelectAllEx(false); break;
        case M_EDIT_DESELECT_ALL: m_listView->SendSelectionMessage(true); m_listView->DeselectAll(); break;
        case M_EDIT_INVERT_SELECTION: m_listView->SendSelectionMessage(true); m_listView->InvertSelection(); break;
        case M_EDIT_EXPAND_ALL: case M_EDIT_COLLAPSE_ALL:
        {
            m_listView->ToggleAllSuperItems(message->what == M_EDIT_EXPAND_ALL ? true : false);
            break;
        }

        case M_EDIT_EXPAND_SELECTED: case M_EDIT_COLLAPSE_SELECTED:
        {
            m_listView->ToggleSelectedSuperItems(message->what == M_EDIT_EXPAND_SELECTED ? true : false);
            break;
        }

        case M_CONTEXT_SELECT:
        {
            m_listView->SelectSubItemsOfSelection(true);
            break;
        }

        case M_CONTEXT_DESELECT:
        {
            m_listView->SelectSubItemsOfSelection(false);
            break;
        }

        case BZR_MENUITEM_SELECTED:
        {
            // An archiver's menu item has been toggled (we should toggle it to be precise); the
            // item must still be one of the archiver's menu
            const BMenuItem* source = static_cast<const BMenuItem*>(message->GetPointer("source", NULL));
            if (m_archiver && m_archiver->SettingsMenu() && source != NULL)
            {
                std::vector<BMenu*> menus = {m_archiver->SettingsMenu()};
                while (menus.empty() == false)
                {
                    BMenu* menu = menus.back();
                    menus.pop_back();
                    for (int32 i = 0; i < menu->CountItems(); i++)
                    {
                        BMenuItem* item = menu->ItemAt(i);
                        if (item->Submenu() != NULL)
                            menus.push_back(item->Submenu());
                        else if (item == source && menu->IsRadioMode() == false)
                            item->SetMarked(!item->IsMarked());
                    }
                }
            }
            break;
        }

        case M_SAVE_AS_DEFAULT:
        {
            auto alert = MakeAlert(K_APP_TITLE, str(S_SAVE_AS_DEFAULT_CONFIRM), str(S_DONT_SAVE), str(S_SAVE));
            alert->SetShortcut(0, keys::kEscape);
            Ask(std::move(alert), M_ANSWER_SAVE_DEFAULT);
            break;
        }

        case M_ANSWER_SAVE_DEFAULT:
        {
            if (message->GetInt32(kWhich, 0) == 1)
                SaveSettingsAsDefaults();
            break;
        }

        case M_SAVE_TO_ARCHIVE:
        {
            auto alert = MakeAlert(K_APP_TITLE, str(S_SAVE_TO_ARCHIVE_CONFIRM), str(S_DONT_SAVE), str(S_SAVE));
            alert->SetShortcut(0, keys::kEscape);
            Ask(std::move(alert), M_ANSWER_SAVE_ARCHIVE);
            break;
        }

        case M_ANSWER_SAVE_ARCHIVE:
        {
            if (message->GetInt32(kWhich, 0) == 1 && m_archiver)
                SaveSettingsToArchive(NULL);
            break;
        }

        case M_SAVE_ARK_AS_DEFAULT:
        {
            if (!m_archiver)
                break;
            BString confirmStr;
            confirmStr.SetToFormat(str(S_SAVE_ARK_AS_DEFAULT_CONFIRM), m_archiver->ArchiveType(),
                                   m_archiver->ArchiveType());
            auto alert = MakeAlert(K_APP_TITLE, confirmStr.String(), str(S_DONT_SAVE), str(S_SAVE));
            alert->SetShortcut(0, keys::kEscape);
            Ask(std::move(alert), M_ANSWER_SAVE_ARK_DEFAULT);
            break;
        }

        case M_ANSWER_SAVE_ARK_DEFAULT:
        {
            if (message->GetInt32(kWhich, 0) == 1 && m_archiver)
                m_archiver->SaveSettingsMenu();
            break;
        }

        case M_SAVE_ARK_TO_ARCHIVE:
        {
            if (!m_archiver)
                break;
            BString confirmStr;
            confirmStr.SetToFormat(str(S_SAVE_ARK_TO_ARCHIVE_CONFIRM), m_archiver->ArchiveType());
            auto alert = MakeAlert(K_APP_TITLE, confirmStr.String(), str(S_DONT_SAVE), str(S_SAVE));
            alert->SetShortcut(0, keys::kEscape);
            Ask(std::move(alert), M_ANSWER_SAVE_ARK_ARCHIVE);
            break;
        }

        case M_ANSWER_SAVE_ARK_ARCHIVE:
        {
            if (message->GetInt32(kWhich, 0) == 1 && m_archiver)
                SaveArchiverToArchive(NULL);
            break;
        }

        case M_TOGGLE_COLUMN_SIZE: ToggleColumn(kSizeField); break;
        case M_TOGGLE_COLUMN_PACKED: ToggleColumn(kPackedField); break;
        case M_TOGGLE_COLUMN_RATIO: ToggleColumn(kRatioField); break;
        case M_TOGGLE_COLUMN_PATH: ToggleColumn(kPathField); break;
        case M_TOGGLE_COLUMN_DATE: ToggleColumn(kDateField); break;
        case M_TOGGLE_COLUMN_METHOD: ToggleColumn(kMethodField); break;
        case M_TOGGLE_COLUMN_CRC: ToggleColumn(kCrcField); break;

        case M_FILE_DELETE:
        {
            auto confirm = MakeAlert("", str(S_DELETE_ARCHIVE_WARNING), str(S_NO_DONT_DELETE), str(S_YES_DELETE),
                                     str(S_MOVE_TO_TRASH), BAlertType::Warning, BButtonSpacing::Offset);
            confirm->SetShortcut(0, keys::kEscape);
            Ask(std::move(confirm), M_ANSWER_FILE_DELETE);
            break;
        }

        case M_ANSWER_FILE_DELETE:
        {
            int32 index = message->GetInt32(kWhich, 0);
            if (index == 2)                  // Trash archive (NewGUI port: the desktop's trash)
            {
                if (MoveToTrash(ArchivePath()) == false)
                    break;
            }
            else if (index == 1)           // Delete archive
                m_archiveEntry.Remove();
            else                         // Cancel
                break;

            (void)PostMessage(M_FILE_CLOSE);
            break;
        }

        case M_LOG_CONTEXT_CLEAR: m_logTextView->SetText(""); break;

        default:
            BWindow::MessageReceived(message);
    }
}



// --- Interface Functions ---

void MainWindow::AddToolBar()
{
    gfx::Rect buttonRect{0, 0, K_TOOLBAR_WIDTH + 8, 0};
    gfx::Color backColor = K_TOOLBAR_BACK_COLOR;
    BitmapPool* _bmps = _glob_bitmap_pool;

    // Construct the toolbar buttons
    auto newButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:New", str(S_TOOLBAR_NEW),
                     _bmps->m_tbarNewBmp, nullptr, std::make_unique<BMessage>(M_FILE_NEW), false, backColor,
                     kBelowIcon);
    newButton->SetToolTip(str(S_TOOLBAR_NEW_BH));

    auto openButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:Open", str(S_TOOLBAR_OPEN),
                      _bmps->m_tbarOpenBmp, nullptr, std::make_unique<BMessage>(M_FILE_OPEN), true, backColor,
                      kBelowIcon);
    openButton->SetToolTip(str(S_TOOLBAR_OPEN_BH));

    auto searchButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:Search", str(S_TOOLBAR_SEARCH),
                        _bmps->m_tbarSearchBmp, _bmps->m_tbarSearchDisabledBmp,
                        std::make_unique<BMessage>(M_ACTIONS_SEARCH_ARCHIVE), false, backColor, kBelowIcon);
    searchButton->SetToolTip(str(S_TOOLBAR_SEARCH_BH));

    auto extractButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:Extact", str(S_TOOLBAR_EXTRACT),
                         _bmps->m_tbarExtractBmp, _bmps->m_tbarExtractDisabledBmp,
                         std::make_unique<BMessage>(M_ACTIONS_EXTRACT), true, backColor, kBelowIcon);
    extractButton->SetEnabled(false);
    extractButton->SetToolTip(str(S_TOOLBAR_EXTRACT_BH));

    auto viewButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:View", str(S_TOOLBAR_VIEW),
                      _bmps->m_tbarViewBmp, _bmps->m_tbarViewDisabledBmp, std::make_unique<BMessage>(M_ACTIONS_VIEW),
                      false, backColor, kBelowIcon);
    viewButton->SetEnabled(false);
    viewButton->SetToolTip(str(S_TOOLBAR_VIEW_BH));

    auto addButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:Add", str(S_TOOLBAR_ADD),
                     _bmps->m_tbarAddBmp, _bmps->m_tbarAddDisabledBmp, std::make_unique<BMessage>(M_ACTIONS_ADD),
                     false, backColor, kBelowIcon);
    addButton->SetEnabled(false);
    addButton->SetToolTip(str(S_TOOLBAR_ADD_BH));

    auto deleteButton = std::make_unique<ImageButton>(buttonRect, "MainWindow:Delete", str(S_TOOLBAR_DELETE),
                        _bmps->m_tbarDeleteBmp, _bmps->m_tbarDeleteDisabledBmp,
                        std::make_unique<BMessage>(M_ACTIONS_DELETE), false, backColor, kBelowIcon);
    deleteButton->SetEnabled(false);
    deleteButton->SetToolTip(str(S_TOOLBAR_DELETE_BH));

    // Construct the toolbar object (NewGUI port: its place comes from the window's layout, its
    // height stays the one of Haiku's version)
    float btnWidth, btnHeight;
    newButton->GetPreferredSize(&btnWidth, &btnHeight);
    m_toolBarHeight = btnHeight + 2 * ToolBar::mk_Border + 2;
    m_toolBar = new ToolBar(gfx::Rect{0, 0, Bounds().Width(), m_toolBarHeight}, "MainWindow:ToolBar", backColor);
    m_toolBar->SetExplicitMinSize({kSizeUnset, m_toolBarHeight});
    m_toolBar->SetExplicitMaxSize({kSizeUnlimited, m_toolBarHeight});
    m_toolBar->SetExplicitPreferredSize({kSizeUnset, m_toolBarHeight});

    // Add toolbar buttons to the toolbar object (NewGUI port: they take their size here, Haiku's
    // took it when attached, as the toolbar was in the window before them)
    for (ImageButton* button : {newButton.get(), openButton.get(), searchButton.get(), extractButton.get(),
                                viewButton.get(), addButton.get(), deleteButton.get()})
    {
        button->ResizeToPreferred();
    }
    m_newButton = m_toolBar->AddItem(std::move(newButton));
    m_openButton = m_toolBar->AddItem(std::move(openButton));
    m_toolBar->AddSeparatorItem();
    m_searchButton = m_toolBar->AddItem(std::move(searchButton));
    m_extractButton = m_toolBar->AddItem(std::move(extractButton));
    m_viewButton = m_toolBar->AddItem(std::move(viewButton));
    m_addButton = m_toolBar->AddItem(std::move(addButton));
    m_deleteButton = m_toolBar->AddItem(std::move(deleteButton));
    m_toolBar->AddSeparatorItem(true);
}



void MainWindow::AddInfoBar()
{
    m_infoBarHeight = K_INFOBAR_HEIGHT + 1;
    m_infoBar = new InfoBar(gfx::Rect{0, 0, Bounds().Width(), m_infoBarHeight}, "MainWindow:InfoBar",
                            K_TOOLBAR_BACK_COLOR);
    m_infoBar->SetExplicitMinSize({kSizeUnset, m_infoBarHeight});
    m_infoBar->SetExplicitMaxSize({kSizeUnlimited, m_infoBarHeight});
    m_infoBar->SetExplicitPreferredSize({kSizeUnset, m_infoBarHeight});
}



void MainWindow::AddListView()
{
    // The list of the archive's entries with its columns (NewGUI port: NewGUI's BColumnListView,
    // which has the scroll bars and the expanders itself)
    m_listView = new BeezerListView("MainWindow:ListView");
    m_listView->AddColumns();
    m_listView->SetExplicitMinSize({m_listView->ColumnFor(kNameField)->Width() + 36.0f + 14 + 8, 80});
    UpdateListView();
}



void MainWindow::AddLogTextView()
{
    // Setup the output text view's background (parent) view (the split view takes it)
    gfx::Rect frame{0, 0, 400, 150};
    m_outputBackView = new BevelView(frame, "MainWindow:OutputBackView", btOutset, kFollowAll,
                                     BViewFlag::WillDraw);
    m_outputBackView->SetViewColor(K_BACKGROUND_COLOR);
    m_outputBackView->SetExplicitMinSize({kSizeUnset, 40});

    // Create an inset view just for looks
    auto insetView = std::make_unique<BevelView>(frame.InsetByCopy(K_MARGIN, K_MARGIN),
                                                 "MainWindow:InnerLogBackView", btInset, kFollowAll,
                                                 BViewFlag::WillDraw);
    float edge = insetView->EdgeThickness();
    gfx::Rect insetBounds = insetView->Bounds();

    // Setup the LogTextView with scrolling
    auto logTextView = std::make_unique<LogTextView>(gfx::Rect{0, 0, 100, 100}, "MainWindow:LogTextView",
                                                     kFollowAll, BViewFlag::WillDraw);
    m_logTextView = logTextView.get();
    auto scrollView = std::make_unique<BScrollView>("MainWindow:LogScrollView", std::move(logTextView),
                                                    kFollowAll, BViewFlag::WillDraw, false, true,
                                                    BBorderStyle::None);
    scrollView->MoveTo({edge, edge});
    scrollView->ResizeTo(insetBounds.Width() - 2 * edge, insetBounds.Height() - 2 * edge);
    insetView->AddChild(std::move(scrollView));
    m_outputBackView->AddChild(std::move(insetView));
}



void MainWindow::ToggleColumn(int32 field)
{
    // Toggle the column & menu item
    BColumn* column = m_listView->ColumnFor(field);
    if (column == NULL)
        return;

    column->SetVisible(!column->IsVisible());
    if (BMenuItem* item = m_mainMenu->m_columnsSubMenu->ItemAt(field))
        item->SetMarked(column->IsVisible());
}



void MainWindow::ToggleToolBar()
{
    m_mainMenu->m_settingsMenu->FindItem(M_TOGGLE_TOOLBAR)->SetMarked(!(m_toolBar->IsShown()));
    m_toolBar->Toggle();
}



void MainWindow::ToggleInfoBar()
{
    m_mainMenu->m_settingsMenu->FindItem(M_TOGGLE_INFOBAR)->SetMarked(!(m_infoBar->IsShown()));
    m_infoBar->Toggle();
}



void MainWindow::BarToggled(BMessage* message)
{
    // NewGUI port: the bar resized itself, the layout keeps it so (Haiku's version moved and
    // resized the views below it)
    bool isHidden = message->GetBool(kHidden, false);
    float barHeight = message->GetFloat(kBarHeight, 0);
    BView* bar = message->what == M_TOOLBAR_TOGGLED ? (BView*)m_toolBar : (BView*)m_infoBar;
    float fullHeight = message->what == M_TOOLBAR_TOGGLED ? m_toolBarHeight : m_infoBarHeight;
    float height = isHidden ? fullHeight - barHeight : fullHeight;
    bar->SetExplicitMinSize({kSizeUnset, height});
    bar->SetExplicitMaxSize({kSizeUnlimited, height});
    bar->SetExplicitPreferredSize({kSizeUnset, height});

    if (message->what == M_TOOLBAR_TOGGLED)
        m_mainMenu->m_settingsMenu->FindItem(M_TOGGLE_TOOLBAR)->SetMarked(!isHidden);
    else
        m_mainMenu->m_settingsMenu->FindItem(M_TOGGLE_INFOBAR)->SetMarked(!isHidden);
}



void MainWindow::ToggleActionLog()
{
    // Toggle the activity log (NewGUI port: by collapsing it in the split view)
    m_logHidden = !m_logHidden;
    m_splitView->SetItemCollapsed(1, m_logHidden);
    m_mainMenu->m_settingsMenu->FindItem(M_TOGGLE_LOG)->SetMarked(!m_logHidden);
}



void MainWindow::AdjustColumns()
{
    // Hide columns that the archiver doesn't have info about (NewGUI port: the archiver gets the
    // field numbers in place of Haiku's column pointers and returns those to hide)
    BList columnList;
    for (intptr_t field = kNameField; field <= kCrcField; field++)
        columnList.AddItem((void*)field);

    BList hiddenList = m_archiver->HiddenColumns(&columnList);
    for (int32 i = 0; i < hiddenList.CountItems(); i++)
    {
        int32 field = (int32)(intptr_t)hiddenList.ItemAtFast(i);
        BColumn* column = m_listView->ColumnFor(field);
        if (column != NULL && column->IsVisible())
            ToggleColumn(field);
    }
}



std::vector<std::pair<int32, std::string>> MainWindow::SearchableColumns() const
{
    // The columns the archiver has information for, by their fields (NewGUI port: Haiku's search
    // window got the column pointers and asked the archiver itself)
    BList columnList;
    for (intptr_t field = kNameField; field <= kCrcField; field++)
        columnList.AddItem((void*)field);
    BList hiddenList = m_archiver->HiddenColumns(&columnList);

    std::vector<std::pair<int32, std::string>> columns;
    for (int32 field = kNameField; field <= kCrcField; field++)
    {
        if (hiddenList.HasItem((void*)(intptr_t)field))
            continue;
        std::string title;
        m_listView->ColumnFor(field)->GetColumnName(&title);
        columns.emplace_back(field, title);
    }
    return columns;
}



void MainWindow::Search(BMessage* message)
{
    // Cache the search settings so we can pass it to the SearchWindow the next time
    m_searchSettingsMsg = std::make_unique<BMessage>(*message);
    m_searchSettingsMsg->what = M_SEARCH_CLOSED;

    // Add logtext view descriptive text
    BString searchText = str(S_SEARCHING_FOR);
    searchText << " ";
    searchText.ReplaceFirst("%s", std::string(message->GetString(kExpr, "")).c_str());
    Log(searchText.String(), true, true, false);

    std::string errorString;
    int32 foundCount = m_listView->Search(message, errorString);

    // Add logtext number of entries
    if (foundCount >= 0)
    {
        BString numberOfEntries;
        if (foundCount == 1)
            numberOfEntries = str(S_SEARCHING_ENTRY);
        else
        {
            numberOfEntries = str(S_SEARCHING_ENTRIES);
            numberOfEntries << " ";
            BString count;
            count << foundCount;
            numberOfEntries.ReplaceFirst("%d", count.String());
        }
        Log(numberOfEntries.String(), false, false, false);
    }
    Log(str(S_SEARCHING_DONE), false, false, false);

    if (foundCount == -1)
    {
        // The search window comes back after the alert when it closed after the search
        BString errorStr = str(S_ERROR_IN_REGEXP);
        errorStr << "\n\n'" << errorString.c_str() << "'";
        Ask(MakeAlert("Error", errorStr.String(), str(S_OK), NULL, NULL, BAlertType::Stop), M_ANSWER_SEARCH_ERROR);
    }
}



// --- Update Functions ---

void MainWindow::UpdateListView()
{
    gfx::Color actFore = _prefs_interface.FindColorDef(kPfActFore, K_ACTIVE_FORE_COLOR);
    gfx::Color actBack = _prefs_interface.FindColorDef(kPfActBack, K_ACTIVE_SELECT_COLOR);
    m_listView->SetColor(BColumnListViewColor::SelectionText, actFore);
    m_listView->SetColor(BColumnListViewColor::Selection, actBack);
    m_listView->SetColor(BColumnListViewColor::NonFocusSelection, actBack);
}



void MainWindow::UpdateFileSelectNeeders(bool enable)
{
    // Items that should be enabled when file items are selected, disabled otherwise
    m_viewButton->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_VIEW)->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_OPEN_WITH)->SetEnabled(enable);
}



void MainWindow::UpdateFocusNeeders(bool enable)
{
    // When listview has focus- enable/disable according to selection - otherwise enable
    m_mainMenu->m_editMenu->FindItem(M_EDIT_COPY)->SetEnabled(enable);
}



void MainWindow::UpdateSelectNeeders(bool enable)
{
    // Items that should be enabled when any item is selected, disabled when no selection
    m_mainMenu->m_actionsMenu->FindItem(str(S_EXTRACT_SELECTED))->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_COPY)->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_DELETE)->SetEnabled(enable);
    m_deleteButton->SetEnabled(enable);
}



void MainWindow::UpdateListItemNeeders(bool enable)
{
    // Items that should be disabled when no items are there in the list, enabled otherwise
    m_mainMenu->m_editMenu->FindItem(M_EDIT_EXPAND_SELECTED)->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_COLLAPSE_SELECTED)->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_EXPAND_ALL)->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_COLLAPSE_ALL)->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(str(S_SELECT_ALL))->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_DESELECT_ALL)->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_INVERT_SELECTION)->SetEnabled(enable);
}



void MainWindow::UpdateFolderSelectNeeders(bool enable)
{
    // Items that should enabled when folder items are selected, disabled otherwsie
    m_mainMenu->m_editMenu->FindItem(M_EDIT_EXPAND_SELECTED)->SetEnabled(enable);
    m_mainMenu->m_editMenu->FindItem(M_EDIT_COLLAPSE_SELECTED)->SetEnabled(enable);
}



void MainWindow::UpdateValidArchiveNeeders(bool enable)
{
    // Here the commands that need a valid archive like "Extract" commands etc. are disabled/enabled
    m_addButton->SetEnabled(enable);
    m_extractButton->SetEnabled(enable);
    m_searchButton->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_SEARCH_ARCHIVE)->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_EXTRACT)->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(str(S_EXTRACT_TO))->SetEnabled(enable);
    if (enable == true)
        m_mainMenu->m_actionsMenu->FindItem(str(S_EXTRACT_SELECTED))->SetEnabled(m_listView->HasSelection());
    else
        m_mainMenu->m_actionsMenu->FindItem(str(S_EXTRACT_SELECTED))->SetEnabled(false);

    // Comments-alone we will handle it differently - first the format must support comments,
    BMenuItem* item = m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_COMMENT);
    if (item && !m_badArchive)
        item->SetEnabled(enable);

    // We handle archive passwords differently
    item = m_mainMenu->m_fileMenu->FindItem(M_FILE_PASSWORD);
    if (item)
        item->SetEnabled(enable);

    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_TEST)->SetEnabled(enable);
    m_mainMenu->m_fileMenu->FindItem(M_FILE_DELETE)->SetEnabled(enable);
    m_mainMenu->m_fileMenu->FindItem(M_FILE_ARCHIVE_INFO)->SetEnabled(enable);
    if (m_badArchive)
        enable = false;

    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_ADD)->SetEnabled(enable);
    m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_CREATE_FOLDER)->SetEnabled(enable);
}



void MainWindow::UpdateInfoBar(int32 count, int64 bytes) const
{
    // The below "false" indicate NOT to change the total count/bytes
    m_infoBar->UpdateFilesDisplay(count, 0, false);
    m_infoBar->UpdateBytesDisplay(bytes, 0, false);
}



void MainWindow::UpdateUIAsPerSelection()
{
    bool enable = false;
    bool allDirs = true;
    bool atLeastOneSelection = false;
    for (ListEntry* item : m_listView->Selection())
    {
        atLeastOneSelection = true;
        if (item->IsSuperItem() == false)
        {
            enable = true;
            allDirs = false;
            break;
        }
    }

    UpdateFileSelectNeeders(enable);

    // Because we have allDirs initially to true we need to check for no selection case
    UpdateSelectNeeders(atLeastOneSelection);
    if (atLeastOneSelection == true)
        UpdateFolderSelectNeeders(allDirs);
    else
        UpdateFolderSelectNeeders(false);
}



void MainWindow::UpdateWindowManager(bool isClosing)
{
    if (isClosing)
        m_windowMgr->RemoveWindow(BMessenger(this));
    else
    {
        m_windowMgr->SetTitle(BMessenger(this), Title());
        UpdateWindowsMenu();
        m_windowMgr->UpdateFrom(BMessenger(this), false);
    }
}



void MainWindow::ActivateUIForValidArchive()
{
    // Bad archive may mean corrupted or a non-archive acting like an archive, we can't differentiate
    // as both come from err stream, so give benefit of doubt and enable things as tho valid archive
    UpdateValidArchiveNeeders(true);
    if (m_fileList->CountItems() > 0L || m_dirList->CountItems() > 0L)
        UpdateListItemNeeders(true);

    // Allow context-menu to be invoked from this point on, its safe now as loading is complete
    m_listView->SetContextMenu(m_mainMenu->m_archiveContextMenu.get());
}



void MainWindow::UpdateNewWindow()
{
    m_recentMgr->AddPath(ArchivePath());
    m_windowMgr->UpdateFrom(BMessenger(this), BMessage(M_UPDATE_RECENT), true);
    UpdateRecentMenu();
    UpdateExtractMenu();
    UpdateWindowManager();
}



void MainWindow::UpdateRecentMenu()
{
    m_mainMenu->SetRecentMenu(m_recentMgr->BuildMenu(str(S_OPEN), "refs", AppMessenger()));
    m_openButton->SetContextMenu(m_recentMgr->BuildPopUpMenu(NULL, "refs", AppMessenger()));
}



void MainWindow::UpdateExtractMenu()
{
    // NewGUI port: the items have the path and whether they extract all files in their messages
    // (Haiku's version read the item's label and its menu), so "Extract to" and "Extract selected"
    // get a menu each
    auto build = [this](BMenu* menu, bool allFiles)
    {
        for (int32 i = 0; i < menu->CountItems(); i++)
        {
            if (BMessage* message = menu->ItemAt(i)->Message())
                (void)message->SetBool(kAllFiles, allFiles);
        }
        AddFavouriteExtractPaths(menu, allFiles);
        AddDynamicExtractPaths(menu, allFiles);
        menu->SetTargetForItems(BMessenger(this));
    };

    BMessenger self(this);
    std::unique_ptr<BMenu> extractTo = m_extractMgr->BuildMenu(str(S_EXTRACT_TO), kPath, self);
    std::unique_ptr<BMenu> extractSelected = m_extractMgr->BuildMenu(str(S_EXTRACT_SELECTED), kPath, self);
    build(extractTo.get(), true);
    build(extractSelected.get(), false);
    m_mainMenu->SetExtractPathsMenus(std::move(extractTo), std::move(extractSelected));

    std::unique_ptr<BPopUpMenu> popupMenu = m_extractMgr->BuildPopUpMenu(NULL, kPath, self);
    build(popupMenu.get(), true);
    m_extractButton->SetContextMenu(std::move(popupMenu));
}



void MainWindow::UpdateWindowsMenu()
{
    // Need to reconstruct the window list as something changed - new/close/title change happened
    // (NewGUI port: each item goes to its window, which activates itself)
    BMenu* wndMenu = m_mainMenu->m_windowsMenu;
    (void)wndMenu->RemoveItems(0L, wndMenu->CountItems());
    std::vector<WindowMgr::Window> windows = m_windowMgr->Windows();
    BMessenger self(this);
    for (size_t i = 0; i < windows.size(); i++)
    {
        auto menuItem = std::make_unique<BMenuItem>(windows[i].title, std::make_unique<BMessage>(M_SWITCH_WINDOW),
                                                    i < 10 ? (char)('0' + i) : 0);
        menuItem->SetTarget(windows[i].messenger);
        if (windows[i].messenger == self)
            menuItem->SetMarked(true);
        (void)wndMenu->AddItem(std::move(menuItem));
    }
}



void MainWindow::SetBusyState(bool on) const
{
    // Note - the BarberPole() will NOT adjust pulse when it stops animating
    // as we will be passing false to the "adjustPulse" parameter
    m_infoBar->LoadIndicator()->SetValue(on, on);
}



// --- Delete Functions ----

void MainWindow::ClearDeleteLists()
{
    m_deleteFileList.clear();
    m_deleteDirList.clear();
    m_pendingDelete.reset();
}



void MainWindow::DeleteFilesFromArchive()
{
    if (m_archiver == NULL || m_runningThreads > 0)
        return;

    // Check if archive is NOT readonly
    if (CanWriteArchive() == false)
        return;

    // 0.06: Check if the archiver supports deleting of files
    if (m_archiver->CanDeleteFiles() == false)
    {
        ShowOpNotSupported();
        return;
    }

    // Setup deletion process (NewGUI port: without the status window of Haiku's version, as the
    // window's thread is busy gathering anyway)
    ClearDeleteLists();
    auto msg = std::make_unique<BMessage>(M_ACTIONS_DELETE);
    m_listView->SendSelectionMessage(false);
    m_publicThreadCancel = false;        // Reset this

    BList fileList, dirList;
    std::vector<ListEntry*> hackEntryList;
    int32 count = 0L;

    // The selection is walked as it grows: expanded folders get their entries selected along, which
    // are visible rows after them
    for (ListEntry* selEntry : m_listView->VisibleEntries())
    {
        if (selEntry->IsSelected() == false)
            continue;

        // Addition of files to the list of files to remove
        if (selEntry->IsSuperItem() == false)
        {
            // Don't add file entries if the folder entry has been added (SELECTED) but add files
            // that are at the root i.e. no parent folder (BUG-FIX)
            ListEntry* superItem = m_listView->Superitem(selEntry);
            if (superItem == NULL || superItem->IsSelected() == false)
            {
                BString buf = selEntry->m_fullPath.String();
                buf.ReplaceAll("*", "\\*");
                (void)msg->AddString(kPath, buf.String());
            }

            fileList.AddItem(selEntry);
            count++;
        }
        else           // Addition of folders
        {
            // For add-ons that SupportFolderEntity() == false (like zip) if we simply pass the folder
            // name it won't delete files inside it, we need to pass folder/* but before this we need
            // to escape * with \\* from the path
            if (m_archiver->SupportsFolderEntity() == false)
            {
                BString buf = selEntry->m_fullPath.String();
                buf.ReplaceAll("*", "\\*");         // escape name manually, then add the real wildcard
                buf << '/' << '*';                  // so that names with * are escaped and finally * is appended
                (void)msg->AddString(kPath, buf.String());

                // If a folder is collapsed and selected add all its subitems to our message,
                // else select its subitems this is critical as we rely on selection (as mentioned above)
                if (selEntry->IsExpanded() == false)
                    count += AddFolderToMessage(selEntry, msg.get(), false, &fileList, &dirList, true);
                else
                    m_listView->SelectSubItems(selEntry);  // alter selection so items under this dir are
                                                           // included in the loop
                dirList.AddItem(selEntry);
                count++;
            }
            else
            {
                if (selEntry->IsExpanded() == true)
                    hackEntryList.push_back(selEntry);

                count += m_archiver->Table()->FindUnder(msg.get(), kPath, selEntry->m_fullPath.String(),
                                                        &fileList, &dirList);
                // Don't select any sub-items here as what happens is (since this main loop loops selected
                // items we re-add items that are selected, so don't change selection here)
            }
        }
    }

    // Change selection if needed (for hackentries)
    for (ListEntry* hackEntry : hackEntryList)
        m_listView->SelectSubItems(hackEntry);

    for (int32 i = 0; i < fileList.CountItems(); i++)
        m_deleteFileList.push_back((ListEntry*)fileList.ItemAtFast(i));
    for (int32 i = 0; i < dirList.CountItems(); i++)
        m_deleteDirList.push_back((ListEntry*)dirList.ItemAtFast(i));

    if (count == 0L)
    {
        CancelDelete();
        return;
    }

    (void)msg->AddInt32(kCount, count);
    (void)msg->AddString(kPreparing, str(S_PREPARING_FOR_DELETE));
    (void)msg->AddString(kProgressAction, str(S_DELETING));
    m_pendingDelete = std::move(msg);

    // Don't update infobar - as it will result in recount of items, bytes which will
    // further slow down the process while deleting LARGE number of files (like BeBookmarks.zip)
    // Ask confirmation!!
    auto warnAlert = MakeAlert("Warning", str(S_DELETE_WARNING), str(S_YES_DELETE), str(S_NO_DONT_DELETE),
                               NULL, BAlertType::Warning);
    warnAlert->SetShortcut(1L, keys::kEscape);
    Ask(std::move(warnAlert), M_ANSWER_DELETE);
}



void MainWindow::StartDelete()
{
    // Proceed to remove files
    std::unique_ptr<BMessage> msg = std::move(m_pendingDelete);
    volatile bool* cancel = NULL;
    auto progressWnd = std::make_unique<ProgressWindow>(BMessenger(this), msg.get(), cancel);
    progressWnd->Show();
    if (auto messenger = BLooper::Run(std::move(progressWnd)))
        m_progressWnd = *messenger;

    BMessage* threadInfo = new BMessage('inf_');
    (void)threadInfo->AddMessenger(kProgressMessenger, m_progressWnd);
    (void)threadInfo->AddPointer(kArchiverPtr, (void*)m_archiver);
    (void)threadInfo->AddPointer(::kCancel, (void*)cancel);
    (void)threadInfo->AddMessage(kFileList, *msg);

    Log(str(S_DELETING), true, false, false);
    StartThread(_deletor, "_deletor", threadInfo);
}



void MainWindow::CancelDelete()
{
    ClearDeleteLists();
    m_listView->SendSelectionMessage(true);
    m_listView->SelectionChanged();
}



void MainWindow::DeleteDone(BMessage* message)
{
    status_t result = message->GetInt32(kResult, B_ERROR);
    switch (result)
    {
        case BZR_CANCEL_ARCHIVER:
        {
            // Cancelling a delete is painful
            ClearDeleteLists();
            Ask(MakeAlert("Error", str(S_CRITICAL_ERROR), str(S_OK), NULL, NULL, BAlertType::Stop),
                M_ANSWER_CRITICAL);
            break;
        }

        case BZR_DONE: case BZR_ERRSTREAM_FOUND:
        {
            if (result == BZR_DONE)
            {
                Log(str(S_DELETING_DONE), false, false, false);
                DeleteUpdate();
            }
            else
            {
                Log(str(S_DELETING_ERROR), false, false, false);
                CancelDelete();
            }
            break;
        }

        case BZR_ARCHIVE_PATH_INIT_ERROR:
            ShowArkPathError();
            CancelDelete();
            break;

        default:
            CancelDelete();
            break;
    }
}



void MainWindow::RemoveEntry(ListEntry* entry, size_t& bytesRemoved)
{
    // NewGUI port: a row leaves the list with its subrows, so the entries below it leave the
    // archiver's table and lists as well (they are deleted with it)
    (void)bytesRemoved;
    for (ListEntry* subItem : m_listView->SubItems(entry, true))
    {
        HashEntry* hashEntry = m_archiver->Table()->Find(subItem->m_fullPath.String());
        if (hashEntry != NULL && hashEntry->m_clvItem == subItem)
        {
            (void)(subItem->IsSuperItem() ? m_dirList : m_fileList)->RemoveItem(hashEntry);
            m_archiver->Table()->Delete(hashEntry);
        }
    }

    std::unique_ptr<BRow> removed = m_listView->RemoveRow(entry);
}



void MainWindow::DeleteUpdate()
{
    // Update all hash items, list view of the deleted items
    size_t bytesRemoved = 0;
    m_listView->SendSelectionMessage(false);
    std::set<ListEntry*> doomed;

    // Delete file items by looking it up from the hashtable
    for (ListEntry* selEntry : m_deleteFileList)
    {
        BString path = selEntry->m_fullPath;

        // We put this in a while loop so that archivers like tar delete all occurences of the file
        // if there are duplicate files
        HashEntry* entry(NULL);
        while ((entry = m_archiver->Table()->Find(path.String())) != NULL)
        {
            if (entry->m_clvItem != NULL && doomed.insert(entry->m_clvItem).second)
                bytesRemoved += entry->m_clvItem->m_length;
            m_fileList->RemoveItem(entry);
            m_archiver->Table()->Delete(entry);

            // No need to waste time Find()ing selEntry again if the archiver has only
            // unique files
            if (m_archiver->CanReplaceFiles() == true)
                break;
        }
    }

    // Delete folder items -- we look-up the hashtable and find the CLVItem we need from the list
    // of HashTable folder items
    for (ListEntry* selEntry : m_deleteDirList)
    {
        HashEntry* entry = m_archiver->Table()->Find(selEntry->m_fullPath.String());
        if (entry)
        {
            bytesRemoved += selEntry->m_length;
            m_dirList->RemoveItem(entry);
            m_archiver->Table()->Delete(entry);     // Bug fixed
            doomed.insert(selEntry);
        }
    }

    // Remove the rows from the list: only those whose folder stays, the others go with it; they are
    // all found before the first goes
    std::vector<ListEntry*> topEntries;
    for (ListEntry* entry : doomed)
    {
        bool folderGoes = false;
        for (ListEntry* parent = m_listView->Superitem(entry); parent != NULL; parent = m_listView->Superitem(parent))
        {
            if (doomed.count(parent) > 0)
            {
                folderGoes = true;
                break;
            }
        }
        if (folderGoes == false)
            topEntries.push_back(entry);
    }
    for (ListEntry* entry : topEntries)
        RemoveEntry(entry, bytesRemoved);

    // Update archive size, displays
    m_archiveSize -= bytesRemoved;
    m_infoBar->UpdateFilesDisplay(0L, m_fileList->CountItems() + m_dirList->CountItems(), true);
    m_infoBar->UpdateBytesDisplay(0L, m_archiveSize, true);
    m_listView->SendSelectionMessage(true);
    m_listView->SelectionChanged();
    ClearDeleteLists();
}



// --- Test Functions ---

void MainWindow::TestArchive()
{
    if (m_archiver == NULL || m_runningThreads > 0)
        return;

    // Setup test process
    BMessage msg(M_ACTIONS_TEST);
    volatile bool* cancel = NULL;
    (void)msg.AddInt32(kCount, m_fileList->CountItems());
    (void)msg.AddString(kPreparing, str(S_PREPARING_FOR_TEST));
    (void)msg.AddString(kProgressAction, str(S_TESTING_ARCHIVE));
    auto progressWnd = std::make_unique<ProgressWindow>(BMessenger(this), &msg, cancel);
    progressWnd->Show();
    if (auto messenger = BLooper::Run(std::move(progressWnd)))
        m_progressWnd = *messenger;

    BMessage* threadInfo = new BMessage('inf_');
    (void)threadInfo->AddMessenger(kProgressMessenger, m_progressWnd);
    (void)threadInfo->AddPointer(kArchiverPtr, (void*)m_archiver);
    (void)threadInfo->AddPointer(::kCancel, (void*)cancel);

    Log(str(S_TESTING_ARCHIVE));
    StartThread(_tester, "_tester", threadInfo);
}



void MainWindow::TestDone(BMessage* message)
{
    status_t result = message->GetInt32(kResult, B_ERROR);
    switch (result)
    {
        case BZR_CANCEL_ARCHIVER:
            Log(str(S_TESTING_CANCELLED), false, false, false);
            break;

        case BZR_DONE: case BZR_ERRSTREAM_FOUND:
        {
            Log(result == BZR_DONE ? str(S_TESTING_DONE) : str(S_TESTING_ERROR), false, false, false);
            if (message->HasString(kText))
            {
                std::unique_ptr<BAlert> errAlert;
                if (result == BZR_ERRSTREAM_FOUND)
                {
                    errAlert = MakeAlert("Error", str(S_TESTING_ERRORWARNING), str(S_VIEW_ERROR), str(S_CANCEL),
                                         NULL, BAlertType::Stop);
                }
                else
                {
                    errAlert = MakeAlert("Result", str(S_TESTING_NOERRORFOUND), str(S_VIEW_ERROR), str(S_OK),
                                         NULL, BAlertType::Info);
                }

                errAlert->SetShortcut(1L, keys::kEscape);
                Ask(std::move(errAlert), M_ANSWER_TEST, message);
            }
            break;
        }

        case BZR_ARCHIVE_PATH_INIT_ERROR:
            ShowArkPathError();
            break;

        case BZR_NOT_SUPPORTED:
            ShowOpNotSupported();
            break;
    }
}



// --- Extract Functions ---

void MainWindow::ExtractDone(BMessage* message)
{
    status_t result = message->GetInt32(kResult, B_ERROR);
    BString dirPath = StringAt(*message, kPaths, 0);
    switch (result)
    {
        case BZR_CANCEL_ARCHIVER:
        {
            Log(str(S_EXTRACTION_CANCELLED), true, true, true);
            if (_prefs_extract.FindBoolDef(kPfOpen, true))
                OpenFolder(dirPath.String());
            break;
        }

        case BZR_PASSWORD_ERROR:
        {
            Log(str(S_PASSWORD_ERROR), true, true, true);
            if (message->HasBool(kFailOnNull) == false)
            {
                Ask(MakeAlert("Error", str(S_PASSWORD_ERROR_DESC), str(S_CANCEL), str(S_PASSWORD_SET), NULL,
                              BAlertType::Stop), M_ANSWER_PASSWORD_ERROR);
            }
            break;
        }

        case BZR_DONE:
        {
            Log(str(S_EXTRACTING_DONE), true, true, true);
            if (_prefs_extract.FindBoolDef(kPfOpen, true))
                OpenFolder(dirPath.String());

            if (_prefs_extract.FindBoolDef(kPfQuit, false))
                (void)PostMessage(M_FILE_QUIT);
            else if (_prefs_extract.FindBoolDef(kPfClose, false))
                (void)PostMessage(M_FILE_CLOSE);
            break;
        }

        case BZR_EXTRACT_DIR_INIT_ERROR:
        {
            Log(str(S_EXTRACT_DIR_ERROR), true, true, true);
            break;
        }

        case BZR_ARCHIVE_PATH_INIT_ERROR:
        {
            ShowArkPathError();
            break;
        }

        default:
        {
            Log(str(S_UNKNOWN_ERROR), true, true, true);
            break;
        }
    }
}



void MainWindow::ExtractArchive(const char* dirPath, bool fullArchive)
{
    if (m_archiver == NULL || m_runningThreads > 0)
        return;

    // Setup extraction process (NewGUI port: the window does not close while the thread runs,
    // which Haiku's version ensured with m_criticalSection for "Quit after extract")
    m_publicThreadCancel = false;        // Reset this incase some previous public thread was cancelled
                                         // as it will be checked in AddFolderToMessage()
    BMessage msg(fullArchive == true ? M_EXTRACT_TO : M_EXTRACT_SELECTED_TO);
    (void)msg.AddString(kPaths, dirPath);

    // Don't include folder to the items to be extracted simply because archivers won't include
    // a progress-bar update for folder entries
    if (fullArchive == true)
        (void)msg.AddInt32(kCount, m_fileList->CountItems());
    else
    {
        int32 fileCount = 0L;
        for (ListEntry* selEntry : m_listView->VisibleEntries())
        {
            if (selEntry->IsSelected() == false)
                continue;
            if (selEntry->IsSuperItem() == false)               // File - no problems just add it!
            {
                (void)msg.AddString(kPath, selEntry->m_fullPath.String());
                fileCount++;
            }
            else
            {
                // If a folder is collapsed and selected add all its subitems to our message
                if (selEntry->IsExpanded() == false)    // Count only file entries not folder entries
                    fileCount += AddFolderToMessage(selEntry, &msg, true);
                else
                {
                    // For expanded+selected folders just select all its sub-items
                    // This is because for add-ons that DOES support folder entry instead of JUST
                    // extract that ONE dir (without contents) it would actually extract WITH the contents
                    // So what we do is: Whether the add-on supports folders or NOT we always extract
                    // the contents of a expanded+selected folder by selecting its subitems
                    m_listView->SelectSubItems(selEntry);
                }
            }
        }

        // fileCount shouldn't be zero due to disabling/enabling of the menuitem
        (void)msg.AddInt32(kCount, fileCount);
    }

    (void)msg.AddString(kPreparing, str(S_PREPARING_FOR_EXTRACT));
    (void)msg.AddString(kProgressAction, str(S_EXTRACTING));

    volatile bool* cancel = NULL;
    auto progressWnd = std::make_unique<ProgressWindow>(BMessenger(this), &msg, cancel);
    progressWnd->Show();
    if (auto messenger = BLooper::Run(std::move(progressWnd)))
        m_progressWnd = *messenger;

    BMessage* threadInfo = new BMessage('inf_');
    (void)threadInfo->AddString(kPaths, dirPath);
    (void)threadInfo->AddMessenger(kProgressMessenger, m_progressWnd);
    (void)threadInfo->AddPointer(kArchiverPtr, (void*)m_archiver);
    (void)threadInfo->AddBool(kAllFiles, fullArchive);
    (void)threadInfo->AddPointer(::kCancel, (void*)cancel);
    if (!fullArchive)
        (void)threadInfo->AddMessage(kFileList, msg);

    Log(str(S_EXTRACTING_TO));
    Log(dirPath, false, false, false);
    StartThread(_extractor, "_extractor", threadInfo);
}



bool MainWindow::IsExtractPathValid(const char* path, bool throwAlertErrorIfAny) const
{
    BEntry dirEntry(path, true);
    if (dirEntry.Exists() == false)
    {
        create_directory(path, 0777);
        dirEntry.SetTo(path, true);
    }

    if (dirEntry.IsDirectory() == false)
    {
        if (throwAlertErrorIfAny)
        {
            auto errAlert = MakeAlert("error", str(S_FOLDER_CREATION_FAILED), str(S_OK));
            errAlert->SetShortcut(0L, keys::kEscape);
            Tell(std::move(errAlert));
        }

        return false;
    }

    return true;
}



void MainWindow::ShowExtractPanel(uint32 what)
{
    // NewGUI port: the system's dialog for folders; Haiku's panel had a button for the current folder
    if (m_extractToPanel == NULL)
    {
        m_extractToPanel = std::make_unique<SelectDirPanel>(BMessenger(this), std::string_view(),
                                                            std::make_unique<BMessage>(M_EXTRACT_TO));
        m_extractToPanel->SetButtonLabel(BFilePanelButton::Default, str(S_EXTRACT_SELECT_BUTTON));
    }

    // Set the title for the BFilePanel
    BString titleStr = what == M_ACTIONS_EXTRACT_TO ? str(S_SELECT_EXTRACT_TO_PATH) :
                       str(S_SELECT_EXTRACT_SELECTED_TO_PATH);
    titleStr << Title().c_str() << ":";
    m_extractToPanel->SetTitle(titleStr.String());

    // Reset the message of the BFilePanel
    m_extractToPanel->SetMessage(std::make_unique<BMessage>(what == M_ACTIONS_EXTRACT_TO ? M_EXTRACT_TO
                                                                                        : M_EXTRACT_SELECTED_TO));
    (void)m_extractToPanel->Show();
}



// --- Open Functions ---

int32 MainWindow::AddFolderToMessage(ListEntry* item, BMessage* message, bool countOnlyFiles,
                                     BList* fileList, BList* dirList, bool skipFiles)
{
    // The following code gets all subitems of an item both for expanded/unexpanded items
    int32 count = 0L, folderCount = 0L;
    for (ListEntry* subItem : m_listView->SubItems(item, true))
    {
        if (m_publicThreadCancel == true)
            break;

        count++;
        if (subItem->IsSuperItem() == false)           // File
        {
            if (fileList)
                fileList->AddItem(subItem);

            if (skipFiles == false)
                (void)message->AddString(kPath, subItem->m_fullPath.String());
        }
        else                                        // Folder
        {
            folderCount++;
            BString pathWithTrailingSlash = subItem->m_fullPath.String();
            pathWithTrailingSlash << '/';
            if (dirList)
                dirList->AddItem(subItem);

            if (skipFiles == true)
                pathWithTrailingSlash << '*';

            (void)message->AddString(kPath, pathWithTrailingSlash.String());
        }
    }

    return countOnlyFiles == true ? count - folderCount : count;
}



void MainWindow::AddListEntry(ListEntry* entry)
{
    // NewGUI port: the list takes the entry (it owns its rows); a folder is expanded as the
    // archiver said before it is added
    HashEntry* parent = m_archiver->Table()->Find(entry->m_dirPath.String());
    ListEntry* parentEntry = parent != NULL ? parent->m_clvItem : NULL;
    if (parentEntry != NULL && (parentEntry->m_added == false || parentEntry == entry))
        parentEntry = NULL;

    if (entry->IsSuperItem())
        m_listView->ExpandOrCollapse(entry, entry->StartsExpanded());

    entry->m_added = true;
    (void)m_listView->AddRow(std::unique_ptr<BRow>(entry), parentEntry);
}



int32 MainWindow::AddFoldersFromList(int32 index, int32* totalItems)
{
    // Add split folders at a time, then we will be called again (MessageReceived:M_ADD_ITEMS), Any messages
    // inbetween can be processed this way -- for smaller archives (< split folders) add all at once
    int32 count = m_dirList->CountItems();
    *totalItems = count;
    int32 limit = count, split = 60;
    if (count >= split * 2)
        limit = std::min(count, index + (count / split));

    for (; index < limit; index++)
    {
        ListEntry* dirEntry = ((HashEntry*)m_dirList->ItemAtFast(index))->m_clvItem;
        if (dirEntry != NULL && dirEntry->m_added == false)
            AddListEntry(dirEntry);
    }

    return index;
}



int32 MainWindow::AddItemsFromList(int32 index, int32* totalItems)
{
    // Add split files at a time, then we will be called again (MessageReceived:M_ADD_ITEMS), Any messages
    // inbetween can be processed this way -- for smaller archives (< split files) add all at once
    int32 count = m_fileList->CountItems();
    *totalItems = count;
    int32 limit = count, split = 300;
    if (count >= split * 2)
        limit = std::min(count, index + (count / split));

    for (; index < limit; index++)
    {
        ListEntry* item = ((HashEntry*)m_fileList->ItemAtFast(index))->m_clvItem;
        if (item != NULL && item->m_added == false)
            AddListEntry(item);
    }

    return index;
}



bool MainWindow::SetupArchiver(const char* mimeString)
{
    // Initialise archiver based on the passed-in mimeString, else on the type of the file
    Log(str(S_DETECTING), true, false, false);
    BString type;
    if (mimeString)
        type = mimeString;
    else
    {
        BNode node(&m_archiveEntry);
        BNodeInfo nodeInfo(&node);
        char buffer[B_MIME_TYPE_LENGTH];
        if (nodeInfo.GetType(buffer) == B_OK)
            type = buffer;
    }

    m_archiver = type.Length() > 0 ? ArchiverForMime(type.String()) : NULL;
    if (m_archiver == NULL)        // Handle unsupported types
    {
        Log(str(S_DETECTING_FAILED), false, false, false);
        BString errStr;
        errStr.SetToFormat(str(S_BAD_MIME_TYPE), m_archivePath.Leaf());
        Tell(MakeAlert("error", errStr.String(), str(S_OK)));
        return false;
    }

    Log(str(S_LOADING_DONE), false, false, false);
    Log(str(S_VERIFYING_ARCHIVER), true, false, false);
    status_t errCode = m_archiver->InitCheck();
    if (errCode != BZR_DONE)    // Type is supported, but add-on has error initializing
    {
        switch (errCode)
        {
            case BZR_BINARY_MISSING:           // Add-on couldn't trace its binary
            {
                Log(str(S_DETECTING_FAILED), false, false, false);
                ShowArchiverErrors(errCode);
                return false;
            }

            case BZR_OPTIONAL_BINARY_MISSING:    // Add-on couldn't find a non-critical binary (optional)
            {
                Log(str(S_DETECTING_PARTIALLY_FAILED), false, false, false);
                ShowArchiverErrors(errCode);
                break;
            }
        }
    }
    else
        Log(str(S_SUCESS), false, false, false);

    InitArchiver();
    return true;
}



void MainWindow::InitArchiver()
{
    // NewGUI port: the folding comes from the menu (Haiku's version took it from the saved state only)
    int32 folding = m_mainMenu->m_foldingMenu->FindMarkedIndex();
    m_archiver->SetFoldingLevel((int8)(folding >= 0 ? folding : 3));
    m_archiver->SetIconList(_glob_bitmap_pool->m_iconList);
    m_archiver->SetSettingsDirectoryPath(SettingsDirectory());
    if (m_archiver->NeedsTempDirectory())
        m_archiver->SetTempDirectoryPath(MakeTempDirectory());

    // Remove the "Comments" menu-item if the Archiver's format doesn't support comments
    if (m_archiver->SupportsComment() == false)
    {
        if (BMenuItem* item = m_mainMenu->m_actionsMenu->FindItem(M_ACTIONS_COMMENT))
            (void)m_mainMenu->m_actionsMenu->RemoveItem(item);
    }

    if (m_archiver->SupportsPassword() == false)
    {
        if (BMenuItem* item = m_mainMenu->m_fileMenu->FindItem(M_FILE_PASSWORD))
        {
            (void)m_mainMenu->m_fileMenu->RemoveItem(item);
            // Remove separator item at the end
            (void)m_mainMenu->m_fileMenu->RemoveItems(m_mainMenu->m_fileMenu->CountItems() - 1, 1);
        }
    }

    // The settings of the archiver: its defaults, then those kept with the archive
    m_archiver->LoadSettingsMenu();
    BMessage arkState;
    if (m_createMode == false && LoadArchiverFromArchive(arkState)
        && _prefs_state.FindBoolDef(kPfRestoreArk, true) == true)
    {
        m_archiver->SetSettingsState(arkState);
    }

    // NewGUI port: also while creating (Haiku's version put the menu into the add panel then)
    if (m_archiver->SettingsMenu() != NULL)
        AddArchiverMenu();
}



void MainWindow::AddArchiverMenu()
{
    if (m_archiver->SettingsMenu() == NULL)
        return;

    // NewGUI port: the window's menu bar takes the archiver's menu (a menu owns its submenus)
    std::unique_ptr<BMenu> settingsMenu = m_archiver->ReleaseSettingsMenu();
    if (settingsMenu == NULL)
        return;

    settingsMenu->AddItem(std::make_unique<BMenuItem>(str(S_SAVE_AS_DEFAULT),
                                                      std::make_unique<BMessage>(M_SAVE_ARK_AS_DEFAULT)), 0);
    settingsMenu->AddItem(std::make_unique<BMenuItem>(str(S_SAVE_TO_ARCHIVE),
                                                      std::make_unique<BMessage>(M_SAVE_ARK_TO_ARCHIVE)), 1);
    settingsMenu->AddItem(std::make_unique<BSeparatorItem>(), 2);
    (void)m_mainMenu->AddItem(std::move(settingsMenu), m_mainMenu->IndexOf(m_mainMenu->m_settingsMenu) + 1);
}



void MainWindow::OpenArchive()
{
    // Setup the archiver and get mime from ValidateFileType (NULL if its available in the BNodeInfo or
    //     NULL if no mime string or extension was recognized, if no mimestring but extension, then
    //  a mime string from the rules would be returned
    char* mime = m_ruleMgr->ValidateFileType(&m_archivePath);
    bool ready = SetupArchiver(mime);
    delete[] mime;
    if (ready == false)
    {
        delete m_archiver;
        m_archiver = NULL;
        return;
    }

    Log(str(S_LOADING_ARCHIVE));

    BMessage* openMsg = new BMessage('open');
    (void)openMsg->AddPointer(kArchiverPtr, (void*)m_archiver);
    (void)openMsg->AddString(kPath, ArchivePath());

    // NewGUI port: if the thread runs longer than 1.6 seconds, the status window comes up (Haiku's
    // version polled the thread for that long); the window does not close before the thread is done
    m_opening = true;
    m_openStatusWnd = std::make_unique<StatusWindow>(str(S_PREPARING_FOR_OPEN), BMessenger(this),
                                                     str(S_PLEASE_WAIT), nullptr);
    m_openTimer = std::make_unique<BMessageRunner>(BMessenger(this), BMessage(M_OPEN_SLOW),
                                                   Clock::Time(1600000), 1);
    StartThread(_opener, "_opener", openMsg);
}



void MainWindow::OpenArchivePartTwo(status_t result)
{
    m_openTimer.reset();
    m_openStatusWnd.reset();
    if (m_statusWnd.IsValid())
        (void)m_statusWnd.SendMessage(M_CLOSE);

    SetBusyState(true);
    AdjustColumns();
    if (result == BZR_ERRSTREAM_FOUND)
        m_badArchive = true;

    UpdateNewWindow();
}



// -- Add Functions ---

int32 MainWindow::AddFoldersFromList(BList* folderList, int32 index)
{
    // CALLED ONLY WHEN ADDING FOLDERS TO EXISTING ARCHIVE -- a part at a time for big lists
    // (NewGUI port: returns the index to go on with; Haiku's version returned a count of the added)
    int32 count = folderList->CountItems();
    int32 limit = count, split = 60;
    if (count >= split * 2)
        limit = std::min(count, index + (count / split));

    for (; index < limit; index++)
    {
        ListEntry* dirEntry = ((HashEntry*)folderList->ItemAtFast(index))->m_clvItem;
        if (dirEntry != NULL && dirEntry->m_added == false)
            AddListEntry(dirEntry);
    }

    return index;
}



int32 MainWindow::AddItemsFromList(BList* fileList, int32 index)
{
    // CALLED ONLY WHEN ADDING FILES TO EXISTING ARCHIVE -- a part at a time for big lists
    int32 count = fileList->CountItems();
    int32 limit = count, split = 300;
    if (count >= split * 2)
        limit = std::min(count, index + (count / split));

    for (; index < limit; index++)
    {
        ListEntry* item = ((HashEntry*)fileList->ItemAtFast(index))->m_clvItem;
        if (item != NULL && item->m_added == false)
            AddListEntry(item);
    }

    return index;
}



bool MainWindow::DragSelection(gfx::Point where)
{
    // NewGUI port: the entries are extracted to a temporary folder at once and the files there are
    // dragged, to other programs as file:// URLs (Haiku's version dragged a message that Tracker
    // answered with the folder of the drop, then extracted there)
    if (m_archiver == NULL || m_runningThreads > 0 || m_opening)
        return false;

    std::vector<ListEntry*> selection = m_listView->Selection();
    std::set<ListEntry*> selected(selection.begin(), selection.end());
    auto folderSelected = [this, &selected](ListEntry* entry)
    {
        for (ListEntry* parent = m_listView->Superitem(entry); parent != NULL; parent = m_listView->Superitem(parent))
        {
            if (selected.count(parent) > 0)
                return true;
        }
        return false;
    };

    // What to extract: the selected files, and the selected folders with all their entries
    BMessage files('drag');
    std::vector<ListEntry*> dragged;
    for (ListEntry* entry : selection)
    {
        if (folderSelected(entry))
            continue;

        dragged.push_back(entry);
        if (entry->IsSuperItem())
            AddFolderToMessage(entry, &files, true);
        else
            (void)files.AddString(kPath, entry->m_fullPath.String());
    }
    if (dragged.empty())
        return false;

    BString dirPath = MakeTempDirectory();
    dirPath << "/drag-" << ++m_dragCount;
    if (create_directory(dirPath.String(), 0777) != B_OK)
        return false;

    entry_ref dirRef;
    BEntry(dirPath.String()).GetRef(&dirRef);
    m_publicThreadCancel = false;
    if (CountValues(files, kPath) > 0
        && m_archiver->Extract(&dirRef, &files, NULL, &m_publicThreadCancel) != BZR_DONE)
    {
        Log(str(S_UNKNOWN_ERROR), true, true, true);
        return false;
    }

    // What is dragged: the entries, or with "full paths" (kPfDrag) the top folders they are in
    std::set<std::string> paths;
    bool fullPaths = _prefs_extract.FindBoolDef(kPfDrag, true);
    for (ListEntry* entry : dragged)
    {
        BString path = entry->m_fullPath;
        if (fullPaths && path.FindFirst('/') > 0)
            path.Truncate(path.FindFirst('/'));
        BString full = dirPath;
        full << "/" << path;
        // folders without files come along too
        if (entry->IsSuperItem())
            create_directory(full.String(), 0777);
        paths.insert(full.String());
    }

    BMessage drag(kSimpleData);
    for (const std::string& path : paths)
        (void)drag.AddString(kPaths, path);
    (void)drag.AddString(kDragArchive, ArchivePath());

    gfx::Rect rowRect;
    if (m_listView->GetRowRect(m_listView->RowAt(where), &rowRect) == false)
        rowRect = gfx::Rect{where.x, where.y, where.x + 1, where.y + 1};
    m_listView->ScrollView()->DragMessage(drag, rowRect);
    return true;
}



void MainWindow::CountComplete(BMessage* message)
{
    // Now we really get down to business...
    if (message->GetBool("bzr:cancelled", false) || message->HasInt32(kFiles) == false)
    {
        if (m_createMode == true)
            (void)PostMessage(M_FILE_CLOSE);
        return;
    }

    m_addMessage = std::make_unique<BMessage>(*message);

    // If drag and drop must be confirmed -- do it
    if (message->HasString(kDropFolder) && _prefs_add.FindBoolDef(kPfConfirmDropAdd, true))
    {
        auto confirmAlert = MakeAlert("confirm", str(S_CONFIRM_DROP_ADD), str(S_YES_ADD), str(S_NO));
        confirmAlert->SetShortcut(1, keys::kEscape);
        Ask(std::move(confirmAlert), M_ANSWER_DROP_ADD);
        return;
    }

    CheckAddSize();
}



void MainWindow::CheckAddSize()
{
    if (m_addMessage == NULL)
        return;

    off_t totalSize = m_addMessage->GetInt64(kSize, 0);
    if (_prefs_add.FindBoolDef(kPfWarnBeforeAdd, true))
    {
        // if more than "n" MB is being added, warn, get "n" from prefs or default to 100 MB
        if (totalSize > (off_t)_prefs_add.FindInt16Def(kPfWarnAmount, 100) * 1024 * 1024)
        {
            BString confirmStr;
            confirmStr.SetToFormat(str(S_MANY_FILES_TO_ADD), LocaleStringFromBytes(totalSize).String());
            auto confirmAlert = MakeAlert("confirm", confirmStr.String(), str(S_YES_ADD), str(S_NO), NULL,
                                          BAlertType::Warning);
            confirmAlert->SetShortcut(1, keys::kEscape);
            Ask(std::move(confirmAlert), M_ANSWER_ADD_SIZE);
            return;
        }
    }

    PrepareAdd();
}



void MainWindow::PrepareAdd()
{
    if (m_addMessage == NULL)
        return;

    // Add common fields applicable to both "adding at root" or "adding at sub-dir or archive"
    (void)m_addMessage->SetInt32(kCount, m_addMessage->GetInt32(kFiles, 0));

    // Into the folder dropped on, else that of the selection
    BString folder;
    if (m_addMessage->HasString(kDropFolder))
        folder = std::string(m_addMessage->GetString(kDropFolder, "")).c_str();
    else if (ListEntry* selectedItem = m_listView->FirstSelected())
    {
        // If a folder item is selected, add files inside it otherwise add files inside
        // the directory of the selected file item
        if (selectedItem->IsSuperItem())
            folder = selectedItem->m_fullPath;
        else if (selectedItem->OutlineLevel() > 0)
            folder = selectedItem->m_dirPath;
    }
    bool addingAtRoot = folder.Length() == 0;

    m_addPaths.clear();
    for (int32 i = 0; i < CountValues(*m_addMessage, kPaths); i++)
        m_addPaths.push_back(StringAt(*m_addMessage, kPaths, i).String());
    m_addIndex = 0;
    m_addSkipped = 0;
    m_addIntoFolder = !addingAtRoot;
    m_addParentPath = folder;

    if (addingAtRoot && m_createMode == true)
    {
        StartAdd();
        return;
    }

    ConfirmNextAdd();
}



void MainWindow::ConfirmNextAdd()
{
    // Confirms overwriting of files/folders, prevents overwriting of file-with-folder and
    // folder-with-file; if all files are skipped (overwriting skipped) nothing is added
    // (NewGUI port: Haiku's ConfirmAddOperation() asked in a loop; here each answer comes as a
    // message and the confirmation goes on from where it was)
    // warnType: 0 = Never replace
    //            1 = Ask before replace
    //            2 = Replace without asking
    //            3 = If file being added has newer modified timestamp
    int8 warnType = _prefs_add.FindInt8Def(kPfReplaceFiles, 1);
    BString parentPath;
    if (m_addParentPath.Length() > 0)
        parentPath << m_addParentPath << "/";

    while (m_addIndex < m_addPaths.size())
    {
        const char* path = m_addPaths[m_addIndex].c_str();
        BString nameBuf = LeafOf(path);
        BString buf = parentPath;
        buf << nameBuf;
        HashEntry* hashEntry = m_archiver->Table()->Find(buf.String());
        if (hashEntry == NULL || hashEntry->m_clvItem == NULL)
        {
            m_addIndex++;
            continue;
        }

        BEntry entry(path, false);
        ListEntry* existing = hashEntry->m_clvItem;
        bool existingEntrySuper = existing->IsSuperItem();
        bool addingEntrySuper = entry.IsDirectory();
        auto skip = [this]()
        {
            m_addPaths.erase(m_addPaths.begin() + m_addIndex);
            m_addSkipped++;
        };

        if (existingEntrySuper != addingEntrySuper)
        {
            // Trying to add file in place of folder or folder in place of file
            BString errorStr = existingEntrySuper ? str(S_CANNOT_ADD_FILE) : str(S_CANNOT_ADD_FOLDER);
            errorStr.ReplaceAll("%s", nameBuf.String());
            Tell(MakeAlert("Error", errorStr.String(), str(S_OK), NULL, NULL, BAlertType::Stop));
            m_addMessage.reset();
            return;
        }

        BString confirmBufStr;
        const char* lastButton = str(S_REPLACE);
        if (existingEntrySuper)        // Replacement of folder
        {
            if (warnType == 0)    // Never replace folders that already exist, so skip them
            {
                skip();
                continue;
            }
            else if (warnType == 2 || warnType == 3)
            {
                // Replace without asking (2), for (3) we don't compare time-stamp of folders
                // so automatically replace as well
                m_addIndex++;
                continue;
            }

            // The warnType left is (1) i.e. to ask the user
            confirmBufStr = str(S_REPLACEDIR_CONFIRM);
            BPath leaf(existing->m_fullPath.String());
            confirmBufStr.ReplaceAll("%s", leaf.Leaf());
        }
        else        // Replacement of file
        {
            if (warnType == 0)    // Never replace files that already exist, so skip them
            {
                skip();
                continue;
            }
            else if (warnType == 2)    // Replace without asking
            {
                m_addIndex++;
                continue;
            }

            time_t existingEntryTime = existing->m_timeValue;
            time_t modTime = 0;
            off_t size = 0;
            entry.GetModificationTime(&modTime);
            entry.GetSize(&size);
            if (warnType == 3)    // Auto-replace if modTime > existingEntryTime
            {
                if (modTime > existingEntryTime)    // means existingFile is older
                    m_addIndex++;
                else                             // means existingFile is newer, so skip new file
                    skip();
                continue;
            }

            // warnType left is (1) i.e. to ask user
            tm mod_tm;
            tm existingTime;
            localtime_r(&modTime, &mod_tm);
            localtime_r(&existingEntryTime, &existingTime);
            char dateTimeBuf[256];
            char existingTimeBuf[256];
            strftime(dateTimeBuf, 256, "%b %d %Y, %I:%M:%S %p", &mod_tm);
            strftime(existingTimeBuf, 256, "%b %d %Y, %I:%M:%S %p", &existingTime);

            if (m_archiver->CanReplaceFiles() == true)
                confirmBufStr = str(S_OVERWRITE_CONFIRM);
            else
            {
                confirmBufStr = str(S_APPEND_CONFIRM);
                lastButton = str(S_APPEND);
            }

            BPath existingLeaf(existing->m_fullPath.String());
            confirmBufStr.ReplaceAll("\t", "    ");
            confirmBufStr.ReplaceAll("%s1", existingLeaf.Leaf());
            confirmBufStr.ReplaceAll("%z1", LocaleStringFromBytes(existing->m_length).String());
            confirmBufStr.ReplaceAll("%d1", existingTimeBuf);
            confirmBufStr.ReplaceAll("%s2", nameBuf.String());
            confirmBufStr.ReplaceAll("%z2", LocaleStringFromBytes(size).String());
            confirmBufStr.ReplaceAll("%d2", dateTimeBuf);
        }

        Ask(MakeAlert("Confirm", confirmBufStr.String(), str(S_CANCEL), str(S_SKIP), lastButton),
            M_ANSWER_ADD_CONFIRM);
        return;
    }

    if (m_addPaths.empty())
    {
        m_addMessage.reset();
        return;
    }

    StartAdd();
}



void MainWindow::ConfirmAddAnswer(int32 which)
{
    if (m_addMessage == NULL || m_addIndex >= m_addPaths.size())
        return;

    if (which == 0L)            // Cancel
    {
        m_addMessage.reset();
        return;
    }
    else if (which == 1L)       // Skip
    {
        m_addPaths.erase(m_addPaths.begin() + m_addIndex);
        m_addSkipped++;
    }
    else                        // Replace or append
        m_addIndex++;

    ConfirmNextAdd();
}



void MainWindow::StartAdd()
{
    std::unique_ptr<BMessage> copyMsg = std::move(m_addMessage);
    if (copyMsg == NULL)
        return;

    (void)copyMsg->RemoveName(kPaths);
    for (const std::string& path : m_addPaths)
        (void)copyMsg->AddString(kPaths, path);
    (void)copyMsg->RemoveName(kWindowMessenger);
    (void)copyMsg->RemoveName(kStatusPtr);
    (void)copyMsg->RemoveName(::kCancel);
    (void)copyMsg->RemoveName(kDropFolder);

    if (m_addIntoFolder)
    {
        // Adding inside a folder of the archive: the files are copied to the same folder in the
        // temporary directory first, from where the archiver adds them
        const char* itemPath = m_addParentPath.String();
        copyMsg->what = M_ACTIONS_ADD;
        MakeTempDirectory();
        BString copyToDir = m_tempDirPath;
        copyToDir << "/" << itemPath;
        create_directory(copyToDir.String(), 0777);

        (void)copyMsg->AddString(kTempPath, copyToDir.String());
        (void)copyMsg->AddString(kLaunchDir, m_tempDirPath.String());
        (void)copyMsg->SetString(kProgressAction, str(S_COPYING));
        (void)copyMsg->SetString(kPreparing, str(S_PREPARING_FOR_ADD));
        (void)copyMsg->AddString(kSuperItemPath, itemPath);                // Will be used in _copier

        volatile bool* cancel = NULL;
        auto progressWnd = std::make_unique<ProgressWindow>(BMessenger(this), copyMsg.get(), cancel);
        progressWnd->Show();
        if (auto messenger = BLooper::Run(std::move(progressWnd)))
            m_progressWnd = *messenger;

        (void)copyMsg->AddMessenger(kProgressMessenger, m_progressWnd);
        (void)copyMsg->AddPointer(::kCancel, (void*)cancel);
        Log(str(S_PREPARING_FOR_ADD), true, false, false);
        Log(" ", false, false, false);
        StartThread(_copier, "_copier", copyMsg.release());
    }
    else           // user is adding at the root of the archive so DON'T copy files to temp
    {
        copyMsg->what = M_READY_TO_ADD;
        (void)copyMsg->AddInt32(kResult, M_SKIPPED);         // Tell READY_TO_ADD we skipped the copying of files
        (void)copyMsg->AddBool("bzr:direct", true);          // and that no thread was started

        // The launching directory is the folder of the files (NewGUI port: the file panel's folder)
        BPath launchPath(m_addPaths.front().c_str());
        BPath parent;
        launchPath.GetParent(&parent);
        (void)copyMsg->AddString(kLaunchDir, parent.Path());
        for (size_t i = m_addPaths.size(); i-- > 0;)
            (void)copyMsg->AddString(kPath, LeafOf(m_addPaths[i].c_str()).String());

        (void)PostMessage(*copyMsg);
    }
}



void MainWindow::ShowAddPanel()
{
    // NewGUI port: the system's dialog picks files and folders; the password field and the
    // archiver's menu of Haiku's panel are not ported yet
    if (m_addPanel == NULL)
    {
        m_addPanel = std::make_unique<BFilePanel>(BFilePanelMode::Open, BMessenger(this),
                                                  _prefs_paths.GetString(kPfDefAddPath, ""),
                                                  BNodeFlavor::File | BNodeFlavor::Directory | BNodeFlavor::Symlink,
                                                  true, std::make_unique<BMessage>(M_ADD));
        m_addPanel->SetButtonLabel(BFilePanelButton::Default, str(S_ADD_BUTTON));
    }

    BString titleStr = str(S_ADD_PANEL_TITLE);
    titleStr << " " << m_archivePath.Leaf();
    m_addPanel->SetTitle(titleStr.String());
    (void)m_addPanel->Show();
}



// --- Settings Functions ---

void MainWindow::SaveSettingsAsDefaults() const
{
    // Save interface, folding state to settings file
    BMessage msg('bezr');
    GetState(msg);
    auto flattened = msg.Flatten();
    if (!flattened)
        return;

    BString path = SettingsDirectory();
    path << "/" << K_SETTINGS_MAINWINDOW;
    BFile file(path.String(), B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);
    (void)file.Write(flattened->data(), flattened->size());
}



void MainWindow::SaveSettingsToArchive(const BMessage* message)
{
    // Save interace, folding state to the archive as an attribute
    BMessage msg('bezr');

    // If no "message" is provided, save the current state
    if (!message)
    {
        GetState(msg);

        // Cache the UI state -- see the destructor for why
        CacheState(m_cachedUIState, msg);
    }
    else    // save the state that is passed in "message"
        msg = *message;

    // Proceed to writing state as attributes (NewGUI port: NewGUI's flattened format)
    auto flattened = msg.Flatten();
    if (!flattened)
        return;

    BNode archiveNode(&m_archiveEntry);
    (void)archiveNode.WriteAttr(K_UI_ATTRIBUTE, B_MESSAGE_TYPE, 0, flattened->data(), flattened->size());
}



void MainWindow::SaveArchiverToArchive(const BMessage* message)
{
    // Save archiver menu to archive (NewGUI port: which of its items are marked; Haiku's version
    // archived the whole menu)
    if (m_archiver->SettingsMenu() == NULL)
        return;

    BMessage msg('arkv');

    // If no "message" is passed save the current archiver menu
    if (!message)
    {
        m_archiver->GetSettingsState(msg);

        // Cache the archiver state
        CacheState(m_cachedArkState, msg);
    }
    else        // else save the state in "message" that is passed
        msg = *message;

    auto flattened = msg.Flatten();
    if (!flattened)
        return;

    BNode archiveNode(&m_archiveEntry);
    (void)archiveNode.WriteAttr(K_ARK_ATTRIBUTE, B_MESSAGE_TYPE, 0, flattened->data(), flattened->size());
}



static bool ReadMessageAttribute(const BEntry& entry, const char* name, BMessage& message)
{
    BNode node(&entry);
    attr_info attribInfo;
    if (node.InitCheck() != B_OK || node.GetAttrInfo(name, &attribInfo) != B_OK || attribInfo.size <= 0
        || attribInfo.size > 1024 * 1024)
    {
        return false;
    }

    std::vector<std::byte> buffer((size_t)attribInfo.size);
    if (node.ReadAttr(name, B_MESSAGE_TYPE, 0, buffer.data(), buffer.size()) != (ssize_t)buffer.size())
        return false;

    return message.Unflatten(buffer).has_value();
}



bool MainWindow::LoadArchiverFromArchive(BMessage& state)
{
    // Load archiver settings from archive's attribute
    if (ReadMessageAttribute(m_archiveEntry, K_ARK_ATTRIBUTE, state) == false)
        return false;

    // Cache the archiver state
    CacheState(m_cachedArkState, state);
    return true;
}



void MainWindow::LoadSettingsFromArchive(const char* path)
{
    // This function is usually called even before the window's Show()
    // So that it won't look ugly (resizing the window after showing it)
    BMessage msg;
    BEntry entry(path);
    if (_prefs_state.FindBoolDef(kPfRestoreUI, true) == true && ReadMessageAttribute(entry, K_UI_ATTRIBUTE, msg))
    {
        // Cache the UI state
        CacheState(m_cachedUIState, msg);
        SetState(msg);
    }
    else
        LoadDefaultSettings();
}



void MainWindow::LoadDefaultSettings()
{
    // Public function as it is called from the application
    // Load UI settings file
    BString path = SettingsDirectory();
    path << "/" << K_SETTINGS_MAINWINDOW;
    BFile file(path.String(), B_READ_ONLY);
    off_t size = 0;
    if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size <= 0 || size > 1024 * 1024)
        return;

    std::vector<std::byte> data((size_t)size);
    if (file.Read(data.data(), data.size()) != (ssize_t)data.size())
        return;

    BMessage msg;
    if (msg.Unflatten(data).has_value())
        SetState(msg);
}



void MainWindow::CacheState(std::unique_ptr<BMessage>& cache, const BMessage& msg)
{
    // Cache the UI state message in a cached member variable
    // The reason why we cache states is because when the user saves the state (UI/archiver) and
    // then does an operation like Add, the saved state (attributes) are blown away (by zip etc)
    // so we cache what we save (if user saves) and resave the cached state when we quit
    cache = std::make_unique<BMessage>(msg);
}



void MainWindow::SetState(const BMessage& msg)
{
    // Restore window size
    if (auto rect = msg.FindRect(kWindowSize); rect.has_value() && rect->Width() > 0 && rect->Height() > 0)
    {
        MoveTo({rect->x0, rect->y0});
        ResizeTo(rect->Width(), rect->Height());
    }

    // Restore toolbar, infobar and action-log visibility
    if (msg.GetBool(kToolBar, true) == false && m_toolBar->IsShown())
        ToggleToolBar();
    if (msg.GetBool(kInfoBar, true) == false && m_infoBar->IsShown())
        ToggleInfoBar();
    if (msg.GetBool(kSplitter, true) == false && m_logHidden == false)
        ToggleActionLog();

    // Restore folding options
    if (msg.HasInt8(kFolding))
    {
        if (BMenuItem* item = m_mainMenu->m_foldingMenu->ItemAt(msg.GetInt8(kFolding, 3)))
            item->SetMarked(true);
    }

    // Restore listview state
    if (auto listState = msg.FindMessage(kListViewState))
        m_listView->SetState(&*listState);

    // Restore the sizes of the list and the log (NewGUI port: the weights of the split view)
    if (auto splitterState = msg.FindMessage(kSplitterState))
    {
        float listWeight = splitterState->GetFloat("weight0", 0);
        float logWeight = splitterState->GetFloat("weight1", 0);
        if (listWeight > 0 && logWeight > 0)
        {
            m_splitView->SetItemWeight(0, listWeight, false);
            m_splitView->SetItemWeight(1, logWeight, true);
        }
    }

    // Restore menu-items to match listview state (the name column is never hidden)
    for (int32 field = kSizeField; field <= kCrcField; field++)
    {
        if (BMenuItem* item = m_mainMenu->m_columnsSubMenu->ItemAt(field))
            item->SetMarked(m_listView->ColumnFor(field)->IsVisible());
    }
}



void MainWindow::GetState(BMessage& msg) const
{
    // Store interface state, folding state to message
    (void)msg.AddBool(kToolBar, m_toolBar->IsShown());
    (void)msg.AddBool(kInfoBar, m_infoBar->IsShown());
    (void)msg.AddBool(kSplitter, !m_logHidden);
    (void)msg.AddRect(kWindowSize, Frame());
    (void)msg.AddInt8(kFolding, (int8)m_mainMenu->m_foldingMenu->FindMarkedIndex());

    BMessage splitterMsg('spst');
    (void)splitterMsg.AddFloat("weight0", m_splitView->ItemWeight(0));
    (void)splitterMsg.AddFloat("weight1", m_splitView->ItemWeight(1));
    (void)msg.AddMessage(kSplitterState, splitterMsg);

    BMessage listMsg('list');
    m_listView->GetState(listMsg);
    (void)msg.AddMessage(kListViewState, listMsg);
}



// -- Thread Functions ---

// NewGUI port: the threads get the window's messenger (kWindowMessenger) and send it their results;
// Haiku's version locked the window and called it

static Archiver* ArchiverOf(const BMessage* message)
{
    return static_cast<Archiver*>(const_cast<void*>(message->GetPointer(kArchiverPtr, NULL)));
}



static volatile bool* CancelOf(const BMessage* message)
{
    return static_cast<volatile bool*>(const_cast<void*>(message->GetPointer(::kCancel, NULL)));
}



int32 MainWindow::_viewer(void* arg)
{
    std::unique_ptr<BMessage> message(reinterpret_cast<BMessage*>(arg));
    Archiver* ark = ArchiverOf(message.get());
    volatile bool* cancel = CancelOf(message.get());
    BMessenger window = message->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger statusWnd = message->GetMessenger(kStatusPtr, BMessenger());
    BString tempPath = StringAt(*message, kTempPath, 0);
    entry_ref tempDirRef;
    BEntry(tempPath.String()).GetRef(&tempDirRef);

    // Extract all files in this message to temp and view/open with them
    status_t lastResult = BZR_DONE;
    int32 count = CountValues(*message, kPath);
    for (int32 i = count - 1; i >= 0; i--)
    {
        if (*cancel == true)
            break;

        BString entryPath = StringAt(*message, kPath, i);
        BMessage msg('msg_');
        (void)msg.AddString(kPath, entryPath.String());

        BMessage logMsg(M_LOG_TEXT);
        (void)logMsg.AddString(kText, str(S_VIEWING));
        (void)window.SendMessage(logMsg);
        (void)logMsg.ReplaceString(kText, entryPath.String());
        (void)logMsg.AddBool("new_line", false);
        (void)window.SendMessage(logMsg);

        status_t result = ark->Extract(&tempDirRef, &msg, NULL, cancel);
        bool fileWasExtracted = false;
        if (*cancel == false && result == BZR_DONE)
        {
            fileWasExtracted = OpenEntry(tempPath.String(), entryPath.String(),
                                         message->what == M_ACTIONS_OPEN_WITH ? true : false);
        }

        // Possibly a password error, report it to the MainWindow
        if (fileWasExtracted == false && ark->SupportsPassword() == true && result == BZR_PASSWORD_ERROR)
            lastResult = BZR_PASSWORD_ERROR;
    }

    (void)statusWnd.SendMessage(M_CLOSE);
    BMessage doneMsg(M_VIEW_DONE);
    (void)doneMsg.AddInt32(kResult, lastResult);
    (void)doneMsg.AddBool(kFailOnNull, true);
    (void)window.SendMessage(doneMsg);
    return BZR_DONE;
}



int32 MainWindow::_counter(void* arg)
{
    // Thread that does getting information about a directory
    // such as number of files, folders and size of directory etc.
    // We have put this up in a thread so that for large directories on slower system it will
    // keep the interface responsive
    std::unique_ptr<BMessage> message(reinterpret_cast<BMessage*>(arg));
    volatile bool* cancel = CancelOf(message.get());
    BMessenger window = message->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger statusWnd = message->GetMessenger(kStatusPtr, BMessenger());

    int32 fileCount(0), folderCount(0);
    off_t totalSize(0);
    int32 count = CountValues(*message, kPaths);
    for (int32 i = count - 1; i >= 0; i--)
    {
        BString path = StringAt(*message, kPaths, i);
        BEntry entry(path.String(), false);         // Do NOT traverse links
        if (entry.IsDirectory() == true)
            GetDirectoryInfo(&entry, fileCount, folderCount, totalSize, cancel);
        else
        {
            off_t size = 0;
            entry.GetSize(&size);
            totalSize += size;
            fileCount++;
        }
    }

    // See we are reusing the message
    message->what = M_COUNT_COMPLETE;
    (void)message->RemoveName(::kCancel);
    (void)message->AddInt32(kFiles, fileCount);                // Add the critical fields as that is what
    (void)message->AddInt32(kFolders, folderCount);            // we are here for in the first place
    (void)message->AddInt64(kSize, totalSize);
    (void)message->AddBool("bzr:cancelled", *cancel);

    (void)statusWnd.SendMessage(M_CLOSE);
    (void)window.SendMessage(*message);
    return BZR_DONE;
}



int32 MainWindow::_copier(void* arg)
{
    // Copies files to kLaunchDir directory before adding to the archive
    // This is done so that files/folder can be added to any dir inside the archive
    // as we will be launching archive from kLaunchDir
    std::unique_ptr<BMessage> msg(reinterpret_cast<BMessage*>(arg));
    status_t result = BZR_DONE;
    volatile bool* cancel = CancelOf(msg.get());
    BMessenger window = msg->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger messenger = msg->GetMessenger(kProgressMessenger, BMessenger());
    BString dirInArchive = StringAt(*msg, kSuperItemPath, 0);
    BString tempDir = StringAt(*msg, kTempPath, 0);

    // Now we must copy the paths to the launchDir folder
    BDirectory destDir(tempDir.String());
    int32 count = CountValues(*msg, kPaths);
    for (int32 i = count - 1; i >= 0; i--)
    {
        if (cancel && *cancel)
            break;

        BString path = StringAt(*msg, kPaths, i);
        BEntry entry(path.String(), false);         // Do NOT TRAVERSE LINKS
        if (entry.IsDirectory() == true)
            result = CopyDirectory(&entry, &destDir, &messenger, cancel);
        else
            result = CopyFile(&entry, &destDir, &messenger, cancel);

        // Make message have new relative paths as THOSE are the refs that will
        // be added to the archive as they are copied now to a temp dir
        BString relPath = dirInArchive;
        relPath << '/' << LeafOf(path.String());
        (void)msg->AddString(kPath, relPath.String());
    }

    (void)messenger.SendMessage(M_CLOSE);

    // Don't delete kLaunchDir as M_READY_TO_ADD of MessageReceived needs it
    (void)msg->RemoveName(kProgressMessenger);
    (void)msg->RemoveName(::kCancel);
    msg->what = M_READY_TO_ADD;
    (void)msg->SetInt32(kResult, result);
    (void)window.SendMessage(*msg);
    return B_OK;
}



int32 MainWindow::_extractor(void* arg)
{
    // Thread that does extraction
    std::unique_ptr<BMessage> msg(reinterpret_cast<BMessage*>(arg));
    Archiver* ark = ArchiverOf(msg.get());
    volatile bool* cancel = CancelOf(msg.get());
    BMessenger window = msg->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger messenger = msg->GetMessenger(kProgressMessenger, BMessenger());
    BString dirPath = StringAt(*msg, kPaths, 0);
    entry_ref refToDir;
    BEntry(dirPath.String()).GetRef(&refToDir);

    status_t result;
    if (msg->GetBool(kAllFiles, true) == false)
    {
        BMessage selection = msg->FindMessage(kFileList).value_or(BMessage());
        result = ark->Extract(&refToDir, &selection, &messenger, cancel);
    }
    else
        result = ark->Extract(&refToDir, NULL, &messenger, cancel);

    (void)messenger.SendMessage(M_CLOSE);
    BMessage backMessage(M_EXTRACT_DONE);
    (void)backMessage.AddInt32(kResult, result);
    (void)backMessage.AddString(kPaths, dirPath.String());
    (void)window.SendMessage(backMessage);
    return result;
}



int32 MainWindow::_adder(void* arg)
{
    // Thread that does adding of files to archive
    std::unique_ptr<BMessage> msg(reinterpret_cast<BMessage*>(arg));
    Archiver* ark = ArchiverOf(msg.get());
    volatile bool* cancel = CancelOf(msg.get());
    BMessenger window = msg->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger messenger = msg->GetMessenger(kProgressMessenger, BMessenger());
    BString relativePath = StringAt(*msg, kLaunchDir, 0);
    bool createMode = msg->GetBool(kCreateMode, false);

    status_t result;
    BMessage newlyAddedPaths;
    if (createMode == true)
    {
        BPath archivePath(StringAt(*msg, "bzr:archive_path", 0).String());
        result = ark->Create(&archivePath, relativePath.String(), msg.get(), &newlyAddedPaths, &messenger, cancel);
    }
    else
        result = ark->Add(false, relativePath.String(), msg.get(), &newlyAddedPaths, &messenger, cancel);

    (void)messenger.SendMessage(M_CLOSE);
    BMessage backMessage(M_ADD_DONE);
    (void)backMessage.AddInt32(kResult, result);
    (void)backMessage.AddMessage(kFileList, newlyAddedPaths);
    (void)window.SendMessage(backMessage);
    return result;
}



int32 MainWindow::_deletor(void* arg)
{
    // Thread that does the deleting of files from archive
    std::unique_ptr<BMessage> msg(reinterpret_cast<BMessage*>(arg));
    Archiver* ark = ArchiverOf(msg.get());
    volatile bool* cancel = CancelOf(msg.get());
    BMessenger window = msg->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger messenger = msg->GetMessenger(kProgressMessenger, BMessenger());
    BMessage selection = msg->FindMessage(kFileList).value_or(BMessage());

    char* outputStr = NULL;
    status_t result = ark->Delete(outputStr, &selection, &messenger, cancel);
    (void)messenger.SendMessage(M_CLOSE);

    BMessage backMessage(M_DELETE_DONE);
    (void)backMessage.AddInt32(kResult, result);
    if (outputStr)
    {
        (void)backMessage.AddString(kText, outputStr);
        delete[] outputStr;
    }
    (void)window.SendMessage(backMessage);
    return result;
}



int32 MainWindow::_tester(void* arg)
{
    // Thread that does the testing
    std::unique_ptr<BMessage> msg(reinterpret_cast<BMessage*>(arg));
    Archiver* ark = ArchiverOf(msg.get());
    volatile bool* cancel = CancelOf(msg.get());
    BMessenger window = msg->GetMessenger(kWindowMessenger, BMessenger());
    BMessenger messenger = msg->GetMessenger(kProgressMessenger, BMessenger());

    char* outputStr = NULL;
    status_t result = ark->Test(outputStr, &messenger, cancel);
    (void)messenger.SendMessage(M_CLOSE);

    BMessage backMessage(M_TEST_DONE);
    (void)backMessage.AddInt32(kResult, result);
    if (outputStr)
    {
        (void)backMessage.AddString(kText, outputStr);
        delete[] outputStr;
    }
    (void)window.SendMessage(backMessage);
    return result;
}



int32 MainWindow::_opener(void* arg)
{
    // Thread that does the opening
    std::unique_ptr<BMessage> msg(reinterpret_cast<BMessage*>(arg));
    Archiver* ark = ArchiverOf(msg.get());
    BMessenger window = msg->GetMessenger(kWindowMessenger, BMessenger());
    entry_ref ref;
    BEntry(StringAt(*msg, kPath, 0).String()).GetRef(&ref);

    status_t result = ark->Open(&ref);
    BMessage backMessage(M_OPEN_PART_TWO);
    (void)backMessage.AddInt32(kResult, result);
    (void)window.SendMessage(backMessage);
    return result;
}



// --- Miscellaneous ---

void MainWindow::AddNewFolder()
{
    // Create a new blank folder and add it to the archive
    if (m_archiver == NULL || m_runningThreads > 0)
        return;

    if (m_archiveEntry.Exists() == false)
    {
        ShowArkPathError();
        return;
    }

    // Check if archiver can add files
    if (CanAddFiles() == false)
        return;

    // 0.06: Check if the archiver can add empty folders
    if (m_archiver->CanAddEmptyFolders() == false)
    {
        ShowOpNotSupported();
        return;
    }

    // Check if archive is on writeable partition
    if (CanWriteArchive() == false)
        return;

    ListEntry* selectedItem = m_listView->FirstSelected();
    bool addingAtRoot = false;
    if (!selectedItem)
        addingAtRoot = true;
    else if (selectedItem->IsSuperItem() == false && selectedItem->OutlineLevel() == 0L)
        addingAtRoot = true;

    BString parentPath;
    if (addingAtRoot == false)
        parentPath = selectedItem->IsSuperItem() ? selectedItem->m_fullPath : selectedItem->m_dirPath;

    BString createDirStr = str(S_CREATE_DIRECTORY_UNDER);
    createDirStr.ReplaceAll("%s", addingAtRoot ? str(S_ROOT) : parentPath.String());

    // NewGUI port: the name comes back as M_ANSWER_NEW_FOLDER (Haiku's GetInput() waited for it)
    auto answer = std::make_unique<BMessage>(M_ANSWER_NEW_FOLDER);
    (void)answer->AddString(kSuperItemPath, parentPath.String());
    auto dirAlert = std::make_unique<InputAlert>(createDirStr.String(), str(S_DIRECTORY_NAME), "", false,
                                                 str(S_CANCEL), str(S_CREATE), nullptr, BMessenger(this),
                                                 std::move(answer));
    BTextView* textView = dirAlert->TextControl()->TextView();
    for (char character : {':', '*', '/', '\\'})
        textView->DisallowChar(character);
    textView->SetMaxBytes(B_FILE_NAME_LENGTH);
    dirAlert->Show();
    (void)BLooper::Run(std::move(dirAlert));
}



void MainWindow::CreateFolder(BMessage* message)
{
    // The answer of AddNewFolder(): the folder is made in the temporary folder and added from there
    std::string folderName(message->GetString(kInputText, ""));
    BString parentPath(std::string(message->GetString(kSuperItemPath, "")).c_str());
    if (m_archiver == NULL || folderName.empty() || m_runningThreads > 0)
        return;

    MakeTempDirectory();
    BString mkdirPath = m_tempDirPath;
    mkdirPath << "/";
    BString folderPath;
    if (parentPath.Length() > 0)
    {
        mkdirPath << parentPath << "/";
        folderPath << parentPath << "/";
    }
    folderPath << folderName.c_str();
    mkdirPath << folderName.c_str();

    // Make sure folderPath is unique
    if (m_archiver->Table()->Find(folderPath.String()) != NULL)
    {
        Tell(MakeAlert("Error", str(S_FOLDER_ALREADY_EXISTS), str(S_OK)));
        return;
    }

    Log(str(S_CREATING_FOLDER), true, false, false);
    Log(" ", false, false, false);

    // NewGUI port: the archiver adds it here at once (Haiku's version showed a status window
    // meanwhile, which could not draw while the window's thread was busy)
    create_directory(mkdirPath.String(), 0777);
    BMessage addMsg;
    (void)addMsg.AddString(kPath, folderPath.String());
    BMessage newlyAddedPaths;
    status_t result = m_archiver->Add(false, m_tempDirPath.String(), &addMsg, &newlyAddedPaths, NULL, NULL);

    BMessage doneMsg(M_ADD_DONE);
    (void)doneMsg.AddInt32(kResult, result);
    (void)doneMsg.AddMessage(kFileList, newlyAddedPaths);
    (void)doneMsg.AddBool("bzr:direct", true);
    (void)PostMessage(doneMsg);
}



void MainWindow::EditComment(bool failIfNoComment)
{
    if (m_archiver && m_archiver->SupportsComment() == true)
    {
        char* commentStr = NULL;
        m_archiver->GetComment(commentStr);
        if (failIfNoComment == false || (commentStr && strlen(commentStr) > 0L))
        {
            auto commentWnd = std::make_unique<CommentWindow>(BMessenger(this), Title().c_str(), commentStr,
                                                              nullptr);
            commentWnd->Show();
            (void)BLooper::Run(std::move(commentWnd));
        }
        delete[] commentStr;
    }
}



const char* MainWindow::MakeTempDirectory()
{
    if (m_tempDir == NULL)
        m_tempDirPath = CreateTempDirectory(NULL, &m_tempDir, true);

    return m_tempDirPath.String();
}



void MainWindow::ViewFiles(uint32 what, const BMessage& files)
{
    if (m_runningThreads > 0)
        return;

    // Create temp directory if needed
    MakeTempDirectory();
    m_publicThreadCancel = false;
    auto statusWnd = std::make_unique<StatusWindow>(str(S_EXTRACTING), BMessenger(this), str(S_PLEASE_WAIT),
                                                    &m_publicThreadCancel);
    statusWnd->Show();
    if (auto messenger = BLooper::Run(std::move(statusWnd)))
        m_statusWnd = *messenger;

    BMessage* viewMsg = new BMessage(what);
    for (int32 i = 0; i < CountValues(files, kPath); i++)
        (void)viewMsg->AddString(kPath, StringAt(files, kPath, i).String());
    (void)viewMsg->AddPointer(kArchiverPtr, (void*)m_archiver);
    (void)viewMsg->AddPointer(::kCancel, (void*)(&m_publicThreadCancel));
    (void)viewMsg->AddMessenger(kStatusPtr, m_statusWnd);
    (void)viewMsg->AddString(kTempPath, m_tempDirPath.String());

    // Make extraction (viewing) on separate thread as it will not freeze the interface
    // while extracting large files
    StartThread(_viewer, "_viewer", viewMsg);
}



void MainWindow::EmptyListViewIfNeeded()
{
    // An archiver that cannot open a part reads the whole archive again: the list starts anew
    // (NewGUI port: the table's entries forget the rows first, the archiver deletes the table)
    if (m_archiver->CanPartiallyOpen() == false)
    {
        for (BList* list : {m_fileList, m_dirList})
        {
            for (int32 i = 0; list != NULL && i < list->CountItems(); i++)
                ((HashEntry*)list->ItemAtFast(i))->m_clvItem = NULL;
        }
        m_listView->Clear();
        m_archiveSize = 0;
    }
}



void MainWindow::ShowArkPathError() const
{
    Log(str(S_ARCHIVE_PATH_ERROR), true, true, true);
    Tell(MakeAlert("Error", str(S_ARCHIVE_PATH_ERROR_LONG), str(S_OK), NULL, NULL, BAlertType::Stop));
}



void MainWindow::ShowOpNotSupported() const
{
    Log(str(S_OP_FAILED), true, false, false);
    Tell(MakeAlert("Cannot operate", str(S_NOT_SUPPORTED), str(S_OK), NULL, NULL, BAlertType::Stop));
}



void MainWindow::ShowReadOnlyError() const
{
    Tell(MakeAlert("Cannot operate", str(S_READ_ONLY_ERROR), str(S_OK), NULL, NULL, BAlertType::Stop));
}



bool MainWindow::CanAddFiles() const
{
    // Return true if the archiver supports adding of files (eg: not possible for pure gzip, bzip2)
    if (m_archiver && m_archiver->CanAddFiles() == false)
    {
        ShowOpNotSupported();
        return false;
    }

    return true;
}



bool MainWindow::CanWriteArchive() const
{
    // Since this is ALSO called while creating, don't flag error if archive doesn't exist
    // (NewGUI port: the file system of the archive is asked whether it is read-only)
    if (m_archiveEntry.Exists() == true)
    {
        struct statvfs info;
        if (statvfs(ArchivePath(), &info) == 0 && (info.f_flag & ST_RDONLY) != 0)
        {
            ShowReadOnlyError();
            return false;
        }
    }

    return true;
}



void MainWindow::AddDynamicExtractPaths(BMenu* menu, bool allFiles) const
{
    if (!m_archiver)
        return;

    int32 addedCount = 0L;
    BPath bufPath(ArchivePath());
    bufPath.GetParent(&bufPath);
    BString bufStr = bufPath.Path();

    BMessage msg(M_RECENT_EXTRACT_ITEM);
    (void)msg.AddBool(kDynamic, true);     // dynamic prevents it from going to recent-extract-paths
    (void)msg.AddBool(kAllFiles, allFiles);

    BMessage parentMsg(msg);
    (void)parentMsg.AddString(kPath, bufStr.String());
    menu->AddItem(std::make_unique<BMenuItem>(bufStr.String(), std::make_unique<BMessage>(parentMsg)), 0);
    addedCount++;

    bufStr << '/' << StrippedArchiveName();
    BMessage folderMsg(msg);
    (void)folderMsg.AddString(kPath, bufStr.String());
    menu->AddItem(std::make_unique<BMenuItem>(bufStr.String(), std::make_unique<BMessage>(folderMsg)), 1);
    addedCount++;

    if (menu->CountItems() > addedCount)
        menu->AddItem(std::make_unique<BSeparatorItem>(), addedCount);
}



void MainWindow::AddFavouriteExtractPaths(BMenu* menu, bool allFiles) const
{
    bool genPath = _prefs_paths.FindBoolDef(kPfGenPath, true);
    BString archiveName;
    if (genPath)
        archiveName = StrippedArchiveName();

    auto favPathMsg = _prefs_paths.FindMessage(kPfFavPathsMsg);
    if (!favPathMsg)
        return;

    int32 addedCount = 0L, addIndex = 0L;
    auto addItem = [&](const BString& path)
    {
        auto msg = std::make_unique<BMessage>(M_RECENT_EXTRACT_ITEM);
        (void)msg->AddBool(kDynamic, true);     // dynamic prevents it from going to recent-extract-paths
        (void)msg->AddBool(kAllFiles, allFiles);
        (void)msg->AddString(kPath, path.String());
        menu->AddItem(std::make_unique<BMenuItem>(path.String(), std::move(msg)), addIndex++);
        addedCount++;
    };

    for (int32 i = 0; i < CountValues(*favPathMsg, kPath); i++)
    {
        BString foundPath = StringAt(*favPathMsg, kPath, i);
        addItem(foundPath);
        if (genPath == true && archiveName.Length() > 0)
        {
            BString bufStr = foundPath;
            bufStr << '/' << archiveName;
            addItem(bufStr);
        }
    }

    if (addedCount > 0 && menu->CountItems() > addedCount)
        menu->AddItem(std::make_unique<BSeparatorItem>(), addedCount);
}



BString MainWindow::StrippedArchiveName() const
{
    // Returns the name of the archive without extension
    BString archiveName = m_archivePath.Leaf();
    if (m_archiver->ArchiveExtension() != NULL && archiveName.IFindLast(m_archiver->ArchiveExtension()) > 0)
        archiveName.RemoveLast(m_archiver->ArchiveExtension());

    // NewGUI port: Haiku's version took the extensions of the archive types Beezer handles from the
    // MIME database; these are the extensions of Beezer's rules
    const char* const archiveExtensions[] =
    {
        ".tar", ".zip", ".7z", ".rar", ".lha", ".lzh", ".gz", ".bz2", ".xz", ".zst", ".zoo", ".arj"
    };
    for (const char* extension : archiveExtensions)
    {
        int32 found = archiveName.IFindLast(extension);
        if (found > 1 && found + (int32)strlen(extension) == archiveName.Length())
        {
            archiveName.Remove(found, strlen(extension));
            break;
        }
    }

    // Some generic hardcoded extensions -- grr!! System don't define these
    // neither do the archivers
    const char* const extraExts[] = {".pkg", ".jar", ".tgz", ".tbz", ".tbz2"};
    for (const char* extension : extraExts)
    {
        int32 found = archiveName.IFindLast(extension);
        if (found > 1)
            archiveName.Remove(found, strlen(extension));
    }

    return archiveName;
}
