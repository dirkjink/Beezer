/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#ifndef _IMAGE_BUTTON_H
#define _IMAGE_BUTTON_H

#include <SupportDefs.h>

#include <libngui/Messenger.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Color.hpp>

#include <memory>
#include <string>

#include <beezer/BitmapPool.hpp>
#include <libbeezer/NewGUI.hpp>

// NewGUI port: the button draws with NewGUI's canvas (Draw(DrawContext&)) and its look's labels;
// it keeps Haiku's version's appearance (Be's raised edges when the mouse is over it, sunken and
// darker while pressed, the icon above or left of the text, a triangle for the menu) and its
// interface, with ownership in the signatures (the message, the context menu) and shared
// bitmaps. A click sends a copy of the message to the target, else to the window.

const float kContextWidth = 14;

enum textPosition
{
    kRightOfIcon,
    kBelowIcon
};

class ImageButton : public BView
{
    public:
        ImageButton(gfx::Rect frame, const char* name, const char* text, SharedBitmap bitmap,
                    SharedBitmap disabled, std::unique_ptr<BMessage> message, bool popUpMenu,
                    const gfx::Color& backColor, textPosition textPos = kBelowIcon, bool borders = true,
                    bool smallFont = true, bool hoverHighlight = true,
                    BResizingMode resizeMask = kFollowLeftTop,
                    BViewFlags flags = BViewFlag::WillDraw);
        // For layouts: the size comes from GetPreferredSize() (Haiku's version had a frame only)
        ImageButton(const char* name, const char* text, SharedBitmap bitmap, SharedBitmap disabled,
                    std::unique_ptr<BMessage> message, bool popUpMenu, const gfx::Color& backColor,
                    textPosition textPos = kBelowIcon, bool borders = true, bool smallFont = true,
                    bool hoverHighlight = true);
        virtual ~ImageButton();


        // Inherited hooks
        void                Draw(DrawContext& context) override;
        void                MouseMoved(gfx::Point point, BMouseTransit transit,
                                       const BMessage* dragInfo) override;
        void                MouseDown(gfx::Point point) override;
        void                MouseUp(gfx::Point point) override;
        void                GetPreferredSize(float* width, float* height) override;
        void                WindowActivated(bool state) override;

        // Additional hooks
        virtual void        SetTarget(const BHandler* handler);
        virtual void        SetContextMenu(std::unique_ptr<BPopUpMenu> contextMenu);
        virtual void        SetBorderPadding(float horizontal, float vertical);
        virtual void        GetBorderPadding(float* horizontal, float* vertical);
        virtual void        SetEnabled(bool enable);
        virtual bool        IsEnabled() const;
        virtual void        SetMessage(std::unique_ptr<BMessage> msg);
        virtual BMessage*   Message() const;
        virtual void        SetClickable(bool clickable);
        virtual bool        IsClickable() const;
        virtual status_t    SetMargin(float width, float height);
        virtual void        GetMargin(float* width, float* height);

    protected:
        // Protected hooks
        virtual void        DrawOutsideEdge(gfx::Canvas& canvas, const gfx::Rect& bounds);
        virtual void        DrawShinyEdge(gfx::Canvas& canvas, const gfx::Rect& bounds, bool isPressing);
        virtual void        DrawContextMenuTriangle(gfx::Canvas& canvas, gfx::Point topLeftPoint);
        virtual void        ShowContextMenu();
        gfx::Rect           TriangleRect() const;
        void                InitObject();

        // Protected members
        std::string         m_buttonText;
        const BHandler*     m_handler;
        SharedBitmap        m_clickBitmap,
                            m_disabledBitmap;
        std::unique_ptr<BMessage> m_clickMessage;
        std::unique_ptr<BPopUpMenu> m_contextMenu;
        gfx::Color          m_backColor,
                            m_darkEdge1,
                            m_darkEdge2,
                            m_lightEdge,
                            m_lightEdge2;
        bool                m_drawingTriangle,
                            m_popUpMenu,
                            m_isPushed,
                            m_isEnabled,
                            m_isClickable,
                            m_borders,
                            m_smallFont,
                            m_hoverHighlight,
                            m_mouseInside;
        int                 m_textPosition;
        float               m_fontPlacement,
                            m_marginWidth,
                            m_marginHeight;
};

#endif /* _IMAGE_BUTTON_H */
