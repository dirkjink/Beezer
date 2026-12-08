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

#ifndef _STARTUP_WINDOW_H
#define _STARTUP_WINDOW_H

#include <libngui/Window.hpp>

#include <string>

#include <libbeezer/NewGUI.hpp>

class ImageButton;
class RecentMgr;

#define M_CLOSE_STARTUP 'stcl'

// A label in a color of its own (Haiku's version set the high color of a BStringView, which
// NewGUI's has not)
class HeadingView : public BView
{
    public:
        HeadingView(const char* name, const char* text, const gfx::Color& color);

        void                Draw(DrawContext& context) override;
        void                GetPreferredSize(float* width, float* height) override;
        const std::string&  Text() const;

    private:
        std::string         m_text;
        gfx::Color          m_color;
};


class StartupWindow : public BWindow
{
    public:
        // NewGUI port: the window shows itself only when Show() is called (after BLooper::Run());
        // Haiku's showed itself in the constructor. WantsToShow() says whether the preferences
        // want it shown (startup action 0), else the constructor asked the application for a new
        // or opened archive instead.
        StartupWindow(RecentMgr* recentMgr, bool startup);
        // Tells the application it is gone (Haiku's version did in Quit(), which NewGUI's
        // windows do not let override)
        ~StartupWindow() override;

        // Inherited hooks
        void                MessageReceived(BMessage* message) override;
        bool                QuitRequested() override;

        bool                WantsToShow() const;

    protected:
        void                ShowMenuBelow(std::unique_ptr<BPopUpMenu> menu, ImageButton* button);

        // Protected members
        HeadingView*    m_headingView;
        ImageButton*    m_createBtn,
                        *m_openBtn,
                        *m_openRecentBtn,
                        *m_toolsBtn,
                        *m_prefsBtn;
        RecentMgr*      m_recentMgr;
        bool            m_wantsToShow;
};

#endif /* _STARTUP_WINDOW_H */
