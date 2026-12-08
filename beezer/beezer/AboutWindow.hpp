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

#ifndef _ABOUT_WINDOW_H
#define _ABOUT_WINDOW_H

#include <String.h>

#include <libngui/MessageRunner.hpp>
#include <libngui/TextView.hpp>
#include <libngui/Window.hpp>

#include <memory>
#include <string>

#include <libbeezer/NewGUI.hpp>

#define K_SCROLL_DELAY        35000
#define M_CLOSE_ABOUT        'clab'
#define M_SCROLL_CREDITS     'scrl'

// NewGUI port: the credits scroll on the window's thread, one pixel per message of a
// BMessageRunner; Haiku's version had a thread of its own that locked the window, which NewGUI's
// windows do not allow. The fading at the top is a gradient drawn over the text (Haiku's version
// drew a white band into the view while it scrolled).

class MarqueeView : public BTextView
{
    public:
        MarqueeView(gfx::Rect frame, const char* name, gfx::Rect textRect,
                    BResizingMode resizeMask, BViewFlags flags = BViewFlag::WillDraw);

        // Inherited hooks
        void                Draw(DrawContext& context) override;
};


class AboutWindow : public BWindow
{
    public:
        AboutWindow(const std::string& compileTimeStr);
        // Tells the application it is gone (Haiku's version did in Quit())
        ~AboutWindow() override;

        // Inherited hooks
        void                DispatchMessage(BMessage* message, BHandler* handler) override;
        void                MessageReceived(BMessage* message) override;

        MarqueeView*        CreditsView() const;

    private:
        // Private members
        BView*              m_backView;
        BString             m_lineFeeds;
        MarqueeView*        m_textView;
        float               m_endY;
        std::unique_ptr<BMessageRunner> m_scroller;
};

#endif /* _ABOUT_WINDOW_H */
