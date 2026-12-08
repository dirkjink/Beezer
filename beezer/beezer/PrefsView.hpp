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

#ifndef _PREFS_VIEW_H
#define _PREFS_VIEW_H

#include <String.h>

#include <libngui/Font.hpp>

#include <memory>

#include <beezer/BevelView.hpp>
#include <beezer/BitmapPool.hpp>
#include <libbeezer/NewGUI.hpp>

#define M_REVERT           'pfrv'

// NewGUI port: a page of the preferences. The pages still place their controls with frames below
// each other, sized with ResizeToPreferred(); the revert button's message goes up to the window.
class PrefsView : public BevelView
{
    public:
        PrefsView(gfx::Rect frame, const char* title, const char* description);
        virtual ~PrefsView();

        // Additional hooks
        const char*         Description() const;
        const char*         Title() const;
        virtual bool        IsChecked(BCheckBox* chkBox) const;
        virtual void        Render();
        virtual void        Save();
        virtual void        Load();
        virtual void        SetBitmap(SharedBitmap bmp);
        virtual SharedBitmap Bitmap() const;

    protected:
        // Protected hooks
        void                AddRevertButton();

        // Adds a child and returns it
        template<typename ViewType>
        ViewType*           Add(std::unique_ptr<ViewType> view)
        {
            ViewType* added = view.get();
            AddChild(std::move(view));
            return added;
        }

        // Protected members
        BButton*            m_revertBtn;
        float               m_margin;
        float               m_vGap;
        BFont               m_sectionFont;

    private:
        // Private members
        BString             m_titleStr;
        BString             m_descriptionStr;
        SharedBitmap        m_bitmap;
};

#endif /* _PREFS_VIEW_H */
