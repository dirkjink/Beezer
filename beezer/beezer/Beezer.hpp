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

#ifndef _BEEZER_H
#define _BEEZER_H

#include <libngui/Application.hpp>
#include <libngui/Messenger.hpp>

#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <libbeezer/NewGUI.hpp>

class BitmapPool;
class RecentMgr;
class RuleMgr;
class WindowMgr;

// NewGUI port: the application. It knows its windows by their messengers (NewGUI has no pointers
// to windows of other threads) and the archives by their paths. A new archive's type comes from
// the name chosen in the save dialog (the system's dialog has no menu of types). Not ported: the
// Tracker add-on window and registering the file types (Haiku's MIME database).
class Beezer : public BApplication
{
    public:
        Beezer(int argc = 0, char** argv = NULL);
        ~Beezer() override;

        // Inherited hooks
        void                MessageReceived(BMessage* message) override;
        void                RefsReceived(BMessage* message) override;
        void                ArgvReceived(std::span<const std::string> arguments) override;
        void                ReadyToRun() override;
        bool                QuitRequested() override;

        // Additional hooks
        BMessenger          RegisterWindow(const char* path = NULL);
        void                UnRegisterWindow();
        int32               CountMainWindows() const;
        BMessenger          WindowForPath(const char* path) const;

    private:
        // Private members
        void                InitPaths();
        void                InitPrefs();
        void                ClosePrefs();
        BMessenger          CreateWindow(const char* path);
        void                ShowStartupWindow(bool startup);
        void                ShowOpenPanel();
        void                ShowCreatePanel();
        void                CreateArchive(const BMessage* message);
        void                OpenPaths(const BMessage* message, const char* field);
        void                ShowAddOnWindow(const std::vector<std::string>& paths);

        BMessenger          m_aboutWnd,
                            m_startupWnd,
                            m_prefsWnd,
                            m_splitWnd,
                            m_joinWnd,
                            m_addOnWnd;
        uint32              m_nWindows;
        bool                m_quitting;
        gfx::Rect           m_defaultWindowRect,
                            m_newWindowRect;
        std::string         m_settingsPath,
                            m_docsPath;
        std::unique_ptr<BFilePanel> m_openFilePanel,
                            m_createFilePanel;
        std::unique_ptr<BitmapPool> m_bitmapPool;
        std::unique_ptr<WindowMgr> m_windowMgr;
        std::unique_ptr<RecentMgr> m_recentMgr,
                            m_extractMgr,
                            m_splitFilesMgr,
                            m_splitDirsMgr;
        std::unique_ptr<RuleMgr> m_ruleMgr;
        std::map<std::string, BMessenger> m_windowPaths;
};

#endif /* _BEEZER_H */
