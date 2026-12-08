/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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


#ifndef _ADDON_WINDOW_H
#define _ADDON_WINDOW_H

#include <String.h>

#include <libngui/Window.hpp>

#include <memory>
#include <string>
#include <vector>

#include <libbeezer/NewGUI.hpp>

class Archiver;
class BarberPole;
class BDirectory;
class BeezerStringView;
class BevelView;

#define M_CLOSE_ADDON            'adtx'
#define M_FILENAME_CHANGED        'fnch'

// QuickCreate: an archive of the files given, in their folder. Haiku's Tracker add-on launched it
// with the selected files; under Linux "beezer --create <files>" does (Beezer::ArgvReceived()).
// Without files it waits for files dropped on it.
//
// NewGUI port: the caller shows it and hands it to BLooper::Run(); the application hears of its
// end in the destructor. The window makes its archiver itself (Haiku's version had ArchiveRep for
// it), the thread gets copies of what it needs and answers with a message. Files from several
// folders are added relative to the folder they have in common (the Tracker's selection was always
// in one folder).
class AddOnWindow : public BWindow
{
    public:
        explicit AddOnWindow(const std::vector<std::string>& paths);
        ~AddOnWindow() override;

        // Inherited hooks
        bool                QuitRequested() override;
        void                MessageReceived(BMessage* message) override;

        // The archive the window will create
        std::string         ArchivePath() const;

    private:
        // Private hooks
        bool                ReplaceExtensionWith(const char* newExt);
        void                UpdateStatus(const char* text);
        void                ValidateData();
        void                CreateArchiverAndMenus();
        void                EnableControls(bool enable);
        void                SetPaths(const std::vector<std::string>& paths);
        void                StartCreating();
        void                CreateDone(const BMessage* message);

        // Thread functions
        static int32        _creator(void* arg);

        // Private members
        BevelView*          m_backView,
                            *m_backViewMain,
                            *m_backViewAlt,
                            *m_addView;
        BTextControl*       m_fileName,
                            *m_password;
        BMenuField*         m_arkTypeField,
                            *m_arkSettingsMenuField;
        BPopUpMenu*         m_arkTypePopUp;
        std::vector<std::pair<std::string, std::string>> m_arkTypes;
        BButton*            m_helpBtn,
                            *m_createBtn;
        BeezerStringView*   m_statusStr;
        BStringView*        m_addingFileStr;
        BarberPole*         m_barberPole;
        BString             m_archiveDirPath;
        std::unique_ptr<Archiver> m_archiver;
        BDirectory*         m_tempDir;
        BString             m_tempDirPath;
        std::vector<std::string> m_paths;

        bool                m_readyMode,
                            m_inProgress,
                            m_quitNow;
        volatile bool       m_cancel;
        float               m_strWidthOfArkTypes;
};

#endif /* _ADDON_WINDOW_H */
