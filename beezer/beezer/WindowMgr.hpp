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

#ifndef _WINDOW_MGR_H
#define _WINDOW_MGR_H

#include <libngui/Messenger.hpp>

#include <mutex>
#include <string>
#include <vector>

#include <libbeezer/NewGUI.hpp>

// NewGUI port: the windows are known by their messengers and titles; NewGUI's windows belong to
// their threads, so another thread sends them messages instead of calling them (Haiku's version kept
// BWindow pointers, posted to them and passed its list in the messages). Thread-safe.
class WindowMgr
{
    public:
        struct Window
        {
            BMessenger      messenger;
            std::string     title;
        };

        WindowMgr();
        ~WindowMgr();

        // Public hooks
        bool               AddWindow(const BMessenger& window, const std::string& title);
        bool               RemoveWindow(const BMessenger& window);
        void               SetTitle(const BMessenger& window, const std::string& title);
        void               UpdateFrom(const BMessenger& sourceWnd, bool updateBeApp);
        void               UpdateFrom(const BMessenger& sourceWnd, const BMessage& message, bool updateBeApp);
        int32              CountWindows() const;
        std::vector<Window> Windows() const;

    private:
        // Private members
        mutable std::mutex  m_lock;
        std::vector<Window> m_windows;
        static int32        m_runCount;
};

#endif /* _WINDOW_MGR_H */
