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

#ifndef _MAIN_WINDOW_H
#define _MAIN_WINDOW_H

#include <Entry.h>
#include <OS.h>
#include <List.h>
#include <Path.h>
#include <String.h>

#include <libngui/Messenger.hpp>
#include <libngui/Window.hpp>

#include <memory>
#include <string>
#include <vector>

#include <libbeezer/NewGUI.hpp>

class Archiver;
class BeezerListView;
class BevelView;
class ImageButton;
class InfoBar;
class ListEntry;
class LogTextView;
class MainMenu;
class RecentMgr;
class RuleMgr;
class SelectDirPanel;
class StatusWindow;
class ToolBar;
class WindowMgr;

// NewGUI port: the window of an archive. What changed against Haiku's version:
// - The views are placed by a layout: the menu, the tool bar and the info bar above a split view
//   with the list and the log (Haiku's SplitPane); the log is hidden by collapsing it.
// - NewGUI's alerts do not wait, so each question goes on when its answer arrives as a message
//   (also the confirmations while adding files, a step at a time).
// - The worker threads know the window by its messenger and tell it everything by messages;
//   the window does not close while one runs, it cancels it and closes when it is done.
// - The application hands it the archive as a path (kPath of M_OPEN_REQUESTED); paths of files
//   to add come in "paths" (NewGUI's file panel), not as entry_refs.
// - Dragging entries out extracts them to a temporary folder first and drags the files (Haiku's
//   Tracker told the folder of the drop, and Beezer extracted there); files dropped on the list or
//   the window are added, in the folder of the row dropped on.
// Not ported yet: the archiver menu and the password field in the add panel (the system's dialog
// takes none).
class MainWindow : public BWindow
{
    public:
        MainWindow(gfx::Rect frame, WindowMgr* windowMgr, RecentMgr* recentMgr,
                   RecentMgr* extractMgr, RuleMgr* ruleMgr);
        ~MainWindow() override;

        // Inherited hooks
        bool                QuitRequested() override;
        void                MessageReceived(BMessage* message) override;

        // Public hooks
        void                LoadSettingsFromArchive(const char* path);
        void                LoadDefaultSettings();
        const char*         ArchivePath() const;

        // For the tests
        BeezerListView*     ListView() const;
        LogTextView*        LogView() const;
        bool                IsBusy() const;

    private:
        // Thread functions
        static int32        _extractor(void* arg);
        static int32        _tester(void* arg);
        static int32        _deletor(void* arg);
        static int32        _adder(void* arg);
        static int32        _copier(void* arg);
        static int32        _counter(void* arg);
        static int32        _viewer(void* arg);
        static int32        _opener(void* arg);

        // Private hooks
        void                StartThread(thread_func function, const char* name, BMessage* data);
        bool                ThreadFinished();
        void                Ask(std::unique_ptr<BAlert> alert, uint32 answerCommand,
                                const BMessage* context = NULL);
        void                Tell(std::unique_ptr<BAlert> alert) const;
        void                Log(const char* text, bool newLine = true, bool capitalize = false,
                                bool trim = true) const;

        void                SaveSettingsAsDefaults() const;
        void                SaveSettingsToArchive(const BMessage* message);
        void                SaveArchiverToArchive(const BMessage* message);
        bool                LoadArchiverFromArchive(BMessage& state);
        void                SetState(const BMessage& msg);
        void                GetState(BMessage& msg) const;
        void                CacheState(std::unique_ptr<BMessage>& cache, const BMessage& msg);
        void                UpdateWindowManager(bool isClosing = false);
        void                UpdateWindowsMenu();
        void                UpdateRecentMenu();
        void                UpdateExtractMenu();
        void                UpdateNewWindow();
        void                AddDynamicExtractPaths(BMenu* menu, bool allFiles) const;
        void                AddFavouriteExtractPaths(BMenu* menu, bool allFiles) const;
        BString             StrippedArchiveName() const;
        void                ToggleColumn(int32 field);
        void                ToggleToolBar();
        void                ToggleInfoBar();
        void                ToggleActionLog();
        void                BarToggled(BMessage* message);
        void                AddToolBar();
        void                AddInfoBar();
        void                AddListView();
        void                AddLogTextView();
        void                UpdateListView();
        void                UpdateUIAsPerSelection();
        void                UpdateFileSelectNeeders(bool enable);
        void                UpdateValidArchiveNeeders(bool enable);
        void                UpdateListItemNeeders(bool enable);
        void                UpdateSelectNeeders(bool enable);
        void                UpdateFocusNeeders(bool enable);
        void                UpdateFolderSelectNeeders(bool enable);
        void                ActivateUIForValidArchive();
        void                UpdateInfoBar(int32 count, int64 bytes) const;
        bool                SetupArchiver(const char* mimeString);
        void                AddArchiverMenu();
        void                InitArchiver();
        void                AdjustColumns();
        std::vector<std::pair<int32, std::string>> SearchableColumns() const;
        void                Search(BMessage* message);
        void                OpenArchive();
        void                OpenArchivePartTwo(status_t result);
        void                ViewFiles(uint32 what, const BMessage& files);
        void                ExtractArchive(const char* dirPath, bool fullArchive);
        bool                IsExtractPathValid(const char* path, bool throwAlertErrorIfAny) const;
        void                ShowExtractPanel(uint32 what);
        void                ShowAddPanel();
        void                DeleteFilesFromArchive();
        void                StartDelete();
        void                CancelDelete();
        void                DeleteDone(BMessage* message);
        void                DeleteUpdate();
        void                RemoveEntry(ListEntry* entry, size_t& bytesRemoved);
        void                ExtractDone(BMessage* message);
        void                TestArchive();
        void                TestDone(BMessage* message);
        void                ClearDeleteLists();
        void                SetBusyState(bool on) const;
        void                EditComment(bool failIfNoComment);
        void                AddNewFolder();
        void                CreateFolder(BMessage* message);
        void                EmptyListViewIfNeeded();
        void                ShowOpNotSupported() const;
        void                ShowReadOnlyError() const;
        void                ShowArkPathError() const;
        bool                CanWriteArchive() const;
        bool                CanAddFiles() const;
        const char*         MakeTempDirectory();
        void                AddListEntry(ListEntry* entry);
        int32               AddItemsFromList(int32 start, int32* totalItems);
        int32               AddFoldersFromList(int32 start, int32* totalItems);
        int32               AddItemsFromList(BList* list, int32 start);
        int32               AddFoldersFromList(BList* list, int32 start);
        int32               AddFolderToMessage(ListEntry* item, BMessage* message, bool countOnlyFiles,
                                               BList* fileList = NULL, BList* dirList = NULL,
                                               bool skipFiles = false);
        bool                DragSelection(gfx::Point where);
        void                CountComplete(BMessage* message);
        void                CheckAddSize();
        void                PrepareAdd();
        void                ConfirmNextAdd();
        void                ConfirmAddAnswer(int32 which);
        void                StartAdd();

        // Private members
        MainMenu*           m_mainMenu;
        ToolBar*            m_toolBar;
        InfoBar*            m_infoBar;
        BSplitView*         m_splitView;
        BevelView*          m_outputBackView;
        LogTextView*        m_logTextView;
        ImageButton*        m_newButton,
                            *m_openButton,
                            *m_searchButton,
                            *m_viewButton,
                            *m_addButton,
                            *m_deleteButton,
                            *m_extractButton;
        BeezerListView*     m_listView;
        std::unique_ptr<SelectDirPanel> m_extractToPanel;
        std::unique_ptr<BFilePanel> m_addPanel;
        Archiver*           m_archiver;
        BPath               m_archivePath;
        BEntry              m_archiveEntry;
        entry_ref           m_archiveRef;
        bool                m_logHidden,
                            m_badArchive,
                            m_createMode,
                            m_addStarted,
                            m_opening,
                            m_quitWhenDone;
        BDirectory*         m_tempDir;
        BString             m_tempDirPath;
        BList*              m_fileList,
                            *m_dirList,
                            m_addedFileList,
                            m_addedDirList;
        std::vector<ListEntry*> m_deleteFileList,
                            m_deleteDirList;
        std::unique_ptr<BMessage> m_pendingDelete;
        WindowMgr*          m_windowMgr;
        RecentMgr*          m_recentMgr,
                            *m_extractMgr;
        RuleMgr*            m_ruleMgr;
        std::unique_ptr<BMessage> m_cachedUIState,
                            m_cachedArkState,
                            m_searchSettingsMsg;
        BMessenger          m_searchWnd;
        off_t               m_archiveSize;
        float               m_toolBarHeight,
                            m_infoBarHeight;
        BMessenger          m_progressWnd,
                            m_statusWnd;
        std::unique_ptr<StatusWindow> m_openStatusWnd;
        std::unique_ptr<BMessageRunner> m_openTimer;
        int32               m_runningThreads;
        volatile bool       m_publicThreadCancel;

        // The add operation while it asks its questions
        std::unique_ptr<BMessage> m_addMessage;
        std::vector<std::string> m_addPaths;
        size_t              m_addIndex;
        int32               m_addSkipped;
        BString             m_addParentPath;
        bool                m_addIntoFolder;
        int32               m_dragCount;
};

#endif /* _MAIN_WINDOW_H */
