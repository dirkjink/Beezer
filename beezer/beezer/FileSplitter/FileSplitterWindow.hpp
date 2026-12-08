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

#ifndef _FILE_SPLITTER_WINDOW_H
#define _FILE_SPLITTER_WINDOW_H

#include <Directory.h>
#include <Entry.h>
#include <String.h>

#include <libngui/Window.hpp>

#include <memory>

#include <libbeezer/NewGUI.hpp>

class BeezerStringView;
class BevelView;
class RecentMgr;
class SelectDirPanel;

#define M_SPLIT_NOW                      'splt'
#define M_SELECT_SPLIT_FILE               'file'
#define M_SELECT_SPLIT_FOLDER             'fold'
#define M_SPLIT_FILE_SELECTED             'fise'
#define M_SPLIT_FOLDER_SELECTED           'flse'
#define M_CUSTOM_SIZE                    'cuss'
#define M_PREDEFINED_SIZE                'pres'
#define M_UPDATE_DATA                    'updd'
#define M_OPERATION_COMPLETE              'opcc'
#define M_SEPARATOR_CHANGED               'spch'

// NewGUI port: the caller shows it and hands it to BLooper::Run(). The thread gets copies of what it
// needs and answers with a message; the self-joining "executable" is a shell script (Haiku's version
// copied its JoinerStub program beside the pieces). The window shows the progress without Haiku's
// animation; its height stays fixed (NewGUI has no B_NOT_V_RESIZABLE, the size limits keep it).
class FileSplitterWindow : public BWindow
{
    public:
        FileSplitterWindow(RecentMgr* files, RecentMgr* dirs);
        ~FileSplitterWindow() override;

        // Inherited hooks
        void                MessageReceived(BMessage* message) override;
        bool                QuitRequested() override;

    private:
        // Private hooks
        void                ToggleWindowHeight(bool expand);
        void                UpdateData();
        void                UpdateRecentMenus();
        void                CreateSelfJoiner();

        // Thread functions
        static int32        _splitter(void* data);

        // Private members
        BevelView*          m_backView,
                            *m_innerView;
        BMenu*              m_fileMenu,
                            *m_folderMenu;
        BMenuField*         m_fileField,
                            *m_folderField,
                            *m_sizeField,
                            *m_prefixField;
        BPopUpMenu*         m_sizePopUp,
                            *m_prefixPopUp;
        BTextControl*       m_filePathView,
                            *m_folderPathView,
                            *m_customSizeView,
                            *m_separatorView;
        BButton*            m_selectFileBtn,
                            *m_selectFolderBtn,
                            *m_splitBtn;
        BStringView*        m_descStr,
                            *m_descStr2,
                            *m_sizeStr;
        BeezerStringView*   m_piecesStr;
        BCheckBox*          m_createChk,
                            *m_openDirChk,
                            *m_closeChk;
        BStatusBar*         m_statusBar;
        std::unique_ptr<SelectDirPanel> m_dirPanel;
        std::unique_ptr<BFilePanel> m_filePanel;
        float               m_hideProgress,
                            m_showProgress,
                            m_minWidth;
        BEntry              m_fileEntry;
        BDirectory          m_destDir;
        BString             m_firstChunkName;
        uint64              m_fragmentSize;
        uint16              m_fragmentCount;
        BString             m_sepString;
        volatile bool       m_cancel;
        bool                m_splitInProgress,
                            m_quitNow;
        RecentMgr*          m_recentSplitFiles,
                            *m_recentSplitDirs;
};

#endif /* _FILE_SPLITTER_WINDOW_H */
