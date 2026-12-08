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

#ifndef _BEEZER_STRING_VIEW_H
#define _BEEZER_STRING_VIEW_H

#include <libngui/Font.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Color.hpp>

#include <string>

#include <libbeezer/NewGUI.hpp>

// NewGUI port: a label with a text color of its own (Haiku's version kept the high color and drew
// through a bitmap against flicker, which NewGUI's views do not need); mouse downs can go to
// another view, as before.
class BeezerStringView : public BView
{
    public:
        BeezerStringView(gfx::Rect frame, const char* name, const char* label,
                         BResizingMode rmask = kFollowLeftTop, BViewFlags flags = BViewFlag::WillDraw);
        virtual ~BeezerStringView();

        // Inherited hooks
        void                MouseDown(gfx::Point point) override;
        void                Draw(DrawContext& context) override;
        void                GetPreferredSize(float* width, float* height) override;
        void                AttachedToWindow() override;

        // Additional hooks
        virtual void        SetHighColor(const gfx::Color& color);
        virtual void        SetText(const char* text);
        virtual const char* Text() const;
        virtual void        SendMouseEventsTo(BView* targetView);

    protected:
        // Data members
        BView*              m_mouseTargetView;
        std::string         m_text;
        gfx::Color          m_foreground;
};

#endif    /* _BEEZER_STRING_VIEW_H */
