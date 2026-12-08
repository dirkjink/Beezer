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

#ifndef _PREFS_LIST_ITEM_H
#define _PREFS_LIST_ITEM_H

#include <libngui/StringItem.hpp>
#include <libngui/gfx/Color.hpp>

#include <beezer/BitmapPool.hpp>
#include <libbeezer/NewGUI.hpp>

// NewGUI port: an item of the list of preference pages, with the page's icon. Haiku's version drew
// the selected item's text bold; NewGUI's items draw with the list's font.
class PrefsListItem : public BStringItem
{
    public:
        PrefsListItem(const char* text, SharedBitmap bmp, bool makeBold = true);
        virtual ~PrefsListItem();

        // Inherited hooks
        void                DrawItem(BView* owner, DrawContext& context, gfx::Rect frame,
                                     const gfx::Color& textColor, bool complete = false) override;
        void                Update(BView* owner, const TextSystem& text, const BFont* font) override;

    private:
        // Private members
        bool                m_makeBold;
        SharedBitmap        m_bitmap;
        gfx::Color          m_selBackColor,
                            m_selTextColor;
};

#endif /* _PREFS_LIST_ITEM_H */
