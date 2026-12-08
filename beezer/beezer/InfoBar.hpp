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

#ifndef _INFO_BAR_H
#define _INFO_BAR_H

#include <List.h>

#include <libngui/View.hpp>
#include <libngui/gfx/Color.hpp>

#include <libbeezer/NewGUI.hpp>

class BarberPole;
class BeezerStringView;

// NewGUI port: draws on NewGUI's canvas; the counts of bytes are 64 bits (Haiku's version took
// 32-bit ones and showed archives over 4 GiB wrongly), the height to restore is the bar's own (it
// was a static shared by all windows). The unused list of slot positions is gone.
class InfoBar : public BView
{
    public:
        InfoBar(gfx::Rect frame, const char* name, const gfx::Color& backColor);
        virtual ~InfoBar();

        // Inherited hooks
        void                Draw(DrawContext& context) override;
        void                AttachedToWindow() override;
        void                MouseDown(gfx::Point point) override;

        // Additional hooks
        virtual void        Redraw();
        virtual void        UpdateFilesDisplay(int32 selectedCount, int32 totalCount, bool setTotalCount);
        virtual void        UpdateBytesDisplay(int64 selectedBytes, int64 totalBytes, bool setTotalBytes);
        virtual void        UpdateBy(int32 countBy, int64 bytesBy);
        virtual void        Toggle();
        virtual bool        IsShown() const;
        virtual float       Height() const;
        BarberPole*         LoadIndicator() const;

        // Static constants
        static constexpr float mk_vertSpacing = 3;
        static constexpr float mk_horizSpacing = 2;

    protected:
        // Protected members
        void                RenderEdges(gfx::Canvas& canvas);
        void                AddSeparatorItem(float wherex, bool finalSeparator);
        BView*              AddSeparatorView(float x, float top, float bottomInset, const gfx::Color& color,
                                             const char* name);

        BView*              m_finalSep,
                            *m_finalSepEdge;
        BeezerStringView*   m_filesStr,
                            *m_bytesStr;
        BarberPole*         m_barberPole;
        bool                m_isHidden;
        int32               m_horizGap,
                            m_vertGap,
                            m_filesTotal,
                            m_selectedFiles;
        float               m_finalX,
                            m_unHiddenHeight;
        BList               m_separatorList;
        int64               m_totalBytes,
                            m_selectedBytes;
        gfx::Color          m_backColor,
                            m_lightEdge,
                            m_darkEdge1,
                            m_darkEdge2,
                            m_darkEdge3;
};

#endif /* _INFO_BAR_H */
