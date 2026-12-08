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

#ifndef _FILE_JOINER_WINDOW_H
#define _FILE_JOINER_WINDOW_H

#include <String.h>

#include <libngui/Window.hpp>

#include <memory>

#include <libbeezer/NewGUI.hpp>

class BeezerStringView;
class BevelView;
class RecentMgr;
class SelectDirPanel;

#define M_SELECT_JOIN_FILE               'sljf'
#define M_SELECT_JOIN_FOLDER             'sldr'
#define M_JOIN_FILE_SELECTED             'jfsl'
#define M_JOIN_FOLDER_SELECTED           'jfsd'
#define M_UPDATE_DATA                    'updd'
#define M_SEPARATOR_CHANGED              'spch'
#define M_CALC_COMPLETE                  'calc'
#define M_REFRESH_INFO                   'reff'
#define M_JOIN_NOW                       'join'
#define M_OPERATION_COMPLETE             'opcc'

// NewGUI port: the caller shows it and hands it to BLooper::Run(). The threads get copies of what
// they need and answer with messages; the window shows the progress without Haiku's animation.
class FileJoinerWindow : public BWindow
{
    public:
        FileJoinerWindow(RecentMgr* dirs);
        ~FileJoinerWindow() override;

        // Inherited hooks
        bool                QuitRequested() override;
        void                MessageReceived(BMessage* message) override;

    private:
        // Private threads
        static int32        _calcsize(void* arg);
        static int32        _joiner(void* arg);

        // Private hooks
        void                UpdateData();
        void                UpdateRecentMenus();
        void                RefreshInfo();
        void                DeleteChunks(const char* firstChunkPathStr, const char* separator);
        void                ToggleWindowHeight(bool expand);

        // Private members
        BevelView*          m_backView,
                            *m_innerView;
        BStringView*        m_descStr,
                            *m_descStr2,
                            *m_sizeStr;
        BeezerStringView*   m_piecesStr;
        BTextControl*       m_filePathView,
                            *m_folderPathView,
                            *m_separatorView;
        BMenu*              m_folderMenu;
        BMenuField*         m_folderField;
        BButton*            m_selectFileBtn,
                            *m_selectFolderBtn,
                            *m_joinBtn,
                            *m_refreshBtn;
        std::unique_ptr<BFilePanel> m_filePanel;
        std::unique_ptr<SelectDirPanel> m_dirPanel;
        BCheckBox*          m_openChk,
                            *m_deleteChk,
                            *m_closeChk;
        bool                m_joinInProgress,
                            m_quitNow;
        int32               m_calcGeneration;
        volatile bool       m_cancel;
        BString             m_separatorStr,
                            m_chunkPathStr,
                            m_dirPathStr;
        int32               m_noOfPieces;
        off_t               m_totalSize;
        BStatusBar*         m_statusBar;
        float               m_hideProgress,
                            m_showProgress,
                            m_minWidth;
        RecentMgr*          m_recentSplitDirs;    // yes split is used for both !
};

#endif /* _FILE_JOINER_WINDOW_H */
