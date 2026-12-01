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

#include <ngui/Bitmap.h>
#include <ngui/Font.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/PopUpMenu.h>
#include <ngui/MenuItem.h>
#include <ngui/Window.h>

#include <cmath>

#include "ImageButton.h"
#include "UIConstants.h"


namespace {


// A line one pixel wide from (x0, y0) to (x1, y1), both included, horizontal or vertical (Haiku's
// StrokeLine() of the pixels of a line)
void
Line(gfx::Canvas& canvas, float x0, float y0, float x1, float y1, const gfx::Color& color)
{
    canvas.FillRect({std::fmin(x0, x1), std::fmin(y0, y1), std::fmax(x0, x1) + 1,
                     std::fmax(y0, y1) + 1}, gfx::Paint{.color = color});
}


gfx::Color
Offset(const gfx::Color& color, int delta)
{
    auto channel = [delta](float value)
    {
        return (uint8)std::lround(std::fmin(std::fmax(value * 255.0f + (float)delta, 0.0f), 255.0f));
    };
    return gfx::Color::FromRgba8(channel(color.r), channel(color.g), channel(color.b),
                                 (uint8)std::lround(color.a * 255.0f));
}


constexpr float kIconSize = 20;


} // namespace



ImageButton::ImageButton(gfx::Rect frame, const char* name, const char* text, SharedBitmap smallIcon,
                         SharedBitmap disabled, std::unique_ptr<BMessage> message, bool popUpMenu,
                         const gfx::Color& bgColor, textPosition textPos, bool borders, bool smallFont,
                         bool hoverHighlight, BResizingMode resizeMask, BViewFlags flags)
    : BView(frame, name, resizeMask, flags),
      m_buttonText(text != NULL ? text : ""),
      m_handler(NULL),
      m_clickBitmap(std::move(smallIcon)),
      m_disabledBitmap(std::move(disabled)),
      m_clickMessage(std::move(message)),
      m_backColor(bgColor),
      m_drawingTriangle(false),
      m_popUpMenu(popUpMenu),
      m_isPushed(false),
      m_isEnabled(true),
      m_isClickable(true),
      m_borders(borders),
      m_smallFont(smallFont),
      m_hoverHighlight(hoverHighlight),
      m_mouseInside(false),
      m_textPosition(textPos)
{
    InitObject();
}



ImageButton::ImageButton(const char* name, const char* text, SharedBitmap smallIcon, SharedBitmap disabled,
                         std::unique_ptr<BMessage> message, bool popUpMenu, const gfx::Color& bgColor,
                         textPosition textPos, bool borders, bool smallFont, bool hoverHighlight)
    : BView(name, BViewFlag::WillDraw),
      m_buttonText(text != NULL ? text : ""),
      m_handler(NULL),
      m_clickBitmap(std::move(smallIcon)),
      m_disabledBitmap(std::move(disabled)),
      m_clickMessage(std::move(message)),
      m_backColor(bgColor),
      m_drawingTriangle(false),
      m_popUpMenu(popUpMenu),
      m_isPushed(false),
      m_isEnabled(true),
      m_isClickable(true),
      m_borders(borders),
      m_smallFont(smallFont),
      m_hoverHighlight(hoverHighlight),
      m_mouseInside(false),
      m_textPosition(textPos)
{
    InitObject();
}



void ImageButton::InitObject()
{
    m_marginWidth = 5;
    m_marginHeight = 4;

    BFont font;
    GetFont(&font);
    if (font.Size() > 10.0f)
    {
        font.SetSize(10.0f);
        SetFont(font);
    }
    FontHeight fontHeight;
    GetFontHeight(&fontHeight);
    m_fontPlacement = std::ceil(fontHeight.ascent + fontHeight.descent) - 1;

    // Calculate the tinted colours for our edges
    m_lightEdge = K_WHITE_COLOR;
    m_lightEdge2 = Offset(m_backColor, -40);
    m_darkEdge1 = TintColor(m_backColor, kDarken2Tint);
    m_darkEdge2 = TintColor(m_backColor, kDarken4Tint);

    SetViewColor(m_backColor);
}



ImageButton::~ImageButton()
{
}



gfx::Rect ImageButton::TriangleRect() const
{
    const gfx::Rect bounds = Bounds();
    return {bounds.x1 - kContextWidth - 2, bounds.y0, bounds.x1, bounds.y1};
}



void ImageButton::Draw(DrawContext& context)
{
    gfx::Canvas& canvas = context.canvas;
    const gfx::Rect bounds = Bounds();
    const bool pushed = m_isPushed && m_mouseInside && m_isEnabled && m_isClickable;

    canvas.FillRect(bounds, gfx::Paint{.color = m_backColor});
    if (pushed || !m_hoverHighlight || m_mouseInside)
    {
        DrawOutsideEdge(canvas, bounds);
        DrawShinyEdge(canvas, bounds, pushed && !m_drawingTriangle);
    }

    // Pressed, the icon and the text move one pixel to the right and down
    const float shift = pushed && !m_drawingTriangle ? 1 : 0;
    const float contentWidth = bounds.Width() - (m_popUpMenu ? kContextWidth : 0);

    // Draw the picture & render the text on its left, check for 'activeness'
    // and for missing data as well (in case we have NULL bmps or text)
    const BBitmap* icon = m_isEnabled ? (m_clickBitmap ? m_clickBitmap.get() : m_disabledBitmap.get())
                                      : (m_disabledBitmap ? m_disabledBitmap.get() : m_clickBitmap.get());
    float iconX = m_marginWidth;
    if (m_textPosition == kBelowIcon && !m_buttonText.empty())
        iconX = std::floor(contentWidth / 2.0f - kIconSize / 2.0f);
    if (icon != NULL)
    {
        const gfx::Rect pixels = icon->Bounds();
        canvas.DrawImage(icon->Image(), {0, 0, pixels.Width(), pixels.Height()},
                         {iconX + shift, m_marginHeight + shift, iconX + shift + kIconSize,
                          m_marginHeight + shift + kIconSize});
    }

    if (!m_buttonText.empty())
    {
        gfx::Point where;
        const bool hasIcon = m_clickBitmap || m_disabledBitmap;
        if (m_textPosition == kRightOfIcon)
            where = {hasIcon ? 2 * m_marginWidth + kIconSize : m_marginWidth,
                     m_marginHeight + m_fontPlacement};
        else
            where = {std::floor(contentWidth / 2.0f - StringWidth(m_buttonText) / 2.0f),
                     (hasIcon ? kIconSize + m_marginHeight + 1 : m_marginHeight + 1) + m_fontPlacement};
        where.x += shift;
        where.y += shift;

        if (m_isEnabled == false)
        {
            // Be's engraved look of a disabled label
            const gfx::Color white = K_WHITE_COLOR;
            Look().DrawLabel(context, m_buttonText, m_backColor, {}, {where.x + 1, where.y + 1}, &white);
        }
        const gfx::Color textColor = m_isEnabled ? K_BLACK_COLOR : TintColor(m_backColor, kDisabledLabelTint);
        Look().DrawLabel(context, m_buttonText, m_backColor, {}, where, &textColor);
    }

    if (m_popUpMenu)
        DrawContextMenuTriangle(canvas, {bounds.x1 - kContextWidth + (m_drawingTriangle && pushed ? 1 : 0),
                                         std::floor(bounds.Height() / 2.0f - 5)
                                         + (m_drawingTriangle && pushed ? 1 : 0)});

    // Darkening the pushed down button (only when borders are on); Haiku's version subtracted 25
    // from each component (B_OP_SUBTRACT)
    if (pushed && m_borders)
    {
        gfx::Rect inside = m_drawingTriangle ? TriangleRect() : bounds;
        if (m_popUpMenu && !m_drawingTriangle)
            inside.x1 -= kContextWidth + 3;
        inside = {inside.x0 + 2, inside.y0 + 2, inside.x1 - 2, inside.y1 - 2};
        canvas.FillRect(inside, gfx::Paint{.color = gfx::Color{0, 0, 0, 25.0f / 255.0f}});
    }
}



void ImageButton::DrawOutsideEdge(gfx::Canvas& canvas, const gfx::Rect& bounds)
{
    if (m_borders == false)
        return;

    const float right = bounds.x1 - 1;
    const float bottom = bounds.y1 - 1;
    Line(canvas, 0, 0, right, 0, m_darkEdge2);
    Line(canvas, 0, bottom, right, bottom, m_darkEdge2);
    Line(canvas, 0, 0, 0, bottom, m_darkEdge2);
    Line(canvas, right, 0, right, bottom, m_darkEdge2);
    Line(canvas, 0, 0, right, 0, m_darkEdge1);
    Line(canvas, 0, 0, 0, bottom, m_darkEdge1);
}



void ImageButton::DrawShinyEdge(gfx::Canvas& canvas, const gfx::Rect& bounds, bool isPressing)
{
    // Draw the four edges. isPressing determines which colour goes to which edge (to give pressed effect)
    if (m_borders == false)
        return;

    const float right = bounds.x1 - 1;
    const float bottom = bounds.y1 - 1;
    if (isPressing == false)
    {
        Line(canvas, 1, 1, right - 1, 1, m_lightEdge);
        Line(canvas, 1, 1, 1, bottom - 1, m_lightEdge);
        Line(canvas, 2, bottom - 1, right - 1, bottom - 1, m_lightEdge2);
        Line(canvas, right - 1, 1, right - 1, bottom - 1, m_lightEdge2);

        // Draw popup menu separator line
        if (m_popUpMenu == true)
        {
            const float x = right - kContextWidth - 3;
            Line(canvas, x, 1, x, bottom - 1, m_lightEdge2);
            Line(canvas, x + 1, 0, x + 1, bottom - 1, m_darkEdge1);
            Line(canvas, x + 2, 1, x + 2, bottom - 1, m_lightEdge);
        }
    }
    else
    {
        Line(canvas, 1, 1, right - 1, 1, m_darkEdge2);
        Line(canvas, 1, 1, 1, bottom - 1, m_darkEdge2);
        Line(canvas, 1, bottom, right, bottom, m_lightEdge);
        Line(canvas, right, 1, right, bottom - 1, m_lightEdge);
        Line(canvas, 2, bottom - 1, right - 1, bottom - 1, m_backColor);
        Line(canvas, right - 1, 1, right - 1, bottom - 1, m_backColor);
    }
}



void ImageButton::DrawContextMenuTriangle(gfx::Canvas& canvas, gfx::Point topLeft)
{
    // Draws the down-pointing triangle: its outline, then a light edge on the upper and the left
    // side and a darker one on the right side
    const gfx::Color slightlyDarker = Offset(m_darkEdge1, -30);
    const gfx::Point points[] = {{topLeft.x + 0.5f, topLeft.y + 0.5f}, {topLeft.x + 8.5f, topLeft.y + 0.5f},
                                 {topLeft.x + 4.5f, topLeft.y + 9.5f}};
    canvas.StrokePolyline(points, true, gfx::Paint{.color = slightlyDarker});
    Line(canvas, topLeft.x + 1, topLeft.y + 1, topLeft.x + 7, topLeft.y + 1, m_lightEdge);
    const gfx::Point light[] = {{topLeft.x + 2.5f, topLeft.y + 2.5f}, {topLeft.x + 4.5f, topLeft.y + 7.5f}};
    canvas.StrokePolyline(light, false, gfx::Paint{.color = m_lightEdge});
    const gfx::Point dark[] = {{topLeft.x + 6.5f, topLeft.y + 2.5f}, {topLeft.x + 5.5f, topLeft.y + 6.5f}};
    canvas.StrokePolyline(dark, false, gfx::Paint{.color = Offset(m_lightEdge2, -18)});
}



void ImageButton::MouseMoved(gfx::Point /*point*/, BMouseTransit transit, const BMessage* /*dragInfo*/)
{
    // NewGUI port: the transit tells whether the mouse is over the button; while a button is
    // pressed the view gets the moves outside as well (the mask of MouseDown())
    const bool inside = transit == BMouseTransit::Entered || transit == BMouseTransit::Inside;
    if (inside && Window() != NULL && !Window()->IsActive() && !m_isPushed)
        return;

    if (inside != m_mouseInside)
    {
        m_mouseInside = inside;
        Invalidate();
    }
}



void ImageButton::MouseDown(gfx::Point point)
{
    if (m_isClickable == false || m_isEnabled == false)
        return;

    SetMouseEventMask(BEventMask::Pointer);

    m_drawingTriangle = m_popUpMenu && m_borders && TriangleRect().Contains(point);
    m_isPushed = true;
    m_mouseInside = true;
    Invalidate();

    if (m_drawingTriangle && m_contextMenu)
        ShowContextMenu();
}



void ImageButton::MouseUp(gfx::Point point)
{
    if (m_isPushed == false)
        return;

    const bool wasTriangle = m_drawingTriangle;
    m_isPushed = false;
    m_drawingTriangle = false;
    m_mouseInside = Bounds().Contains(point);
    Invalidate();

    // A click in the triangle shows the menu (MouseDown()), it does not invoke the button
    if (m_mouseInside == false || wasTriangle || m_isEnabled == false || m_clickMessage == nullptr)
        return;

    BMessenger target = m_handler != NULL ? BMessenger(m_handler) : BMessenger(Window());
    (void)target.SendMessage(*m_clickMessage);
}



void ImageButton::WindowActivated(bool state)
{
    if (state == false && m_mouseInside)
    {
        m_mouseInside = false;
        Invalidate();
    }
    BView::WindowActivated(state);
}



void ImageButton::ShowContextMenu()
{
    if (m_contextMenu == NULL)
        return;

    // Below the button, at its left edge
    const gfx::Point screenPt = ConvertToScreen(gfx::Point{1, Bounds().Height() + 1});
    BMessenger target = m_handler != NULL ? BMessenger(m_handler) : BMessenger(Window());
    BPopUpMenu::GoOptions options;
    (void)m_contextMenu->Go(screenPt, options, [this, target](BMenuItem* selectedItem)
    {
        m_isPushed = false;
        m_drawingTriangle = false;
        Invalidate();
        if (selectedItem == NULL || selectedItem->Message() == NULL)
            return;

        // Some times the caller might need the source (see MainWindow:M_DYNEXTRACT_ITEM it needs source)
        BMessage msg(*selectedItem->Message());
        (void)msg.AddPointer("source", selectedItem);
        (void)target.SendMessage(msg);
    });
}



void ImageButton::GetPreferredSize(float* width, float* height)
{
    // NewGUI port: sizes are pixel counts (Haiku's one less)
    const bool hasIcon = m_clickBitmap || m_disabledBitmap;
    const float textWidth = m_buttonText.empty() ? 0 : StringWidth(m_buttonText);
    if (m_buttonText.empty())
    {
        *height = hasIcon ? m_marginHeight + kIconSize + m_marginHeight : 2 * m_marginHeight + m_fontPlacement + 3;
        *width = m_marginWidth + kIconSize + m_marginWidth;
        return;
    }

    if (m_textPosition == kRightOfIcon)
    {
        *height = hasIcon ? m_marginHeight + kIconSize + m_marginHeight : 2 * m_marginHeight + m_fontPlacement + 3;
        *width = 2 * m_marginWidth + kIconSize + m_marginWidth + std::ceil(textWidth) + 1;
        return;
    }

    *height = hasIcon ? 2 * m_marginHeight + kIconSize + m_fontPlacement + 3 : 2 * m_marginHeight + m_fontPlacement + 3;
    if (m_borders == false)
        *height -= 4;

    // NewGUI port: from the text and the icon alone (Haiku's version started from the frame's
    // width, which a layout would grow with each round)
    *width = std::fmax(std::ceil(textWidth) + 2 * m_marginWidth, kIconSize + 2 * m_marginWidth);
    if (m_popUpMenu)
        *width += kContextWidth;
}



void ImageButton::SetTarget(const BHandler* handler)
{
    m_handler = handler;
}



void ImageButton::SetContextMenu(std::unique_ptr<BPopUpMenu> contextMenu)
{
    m_contextMenu = std::move(contextMenu);
}



void ImageButton::SetBorderPadding(float horizontal, float vertical)
{
    m_marginWidth = horizontal;
    m_marginHeight = vertical;
}



void ImageButton::GetBorderPadding(float* horizontal, float* vertical)
{
    *horizontal = m_marginWidth;
    *vertical = m_marginHeight;
}



void ImageButton::SetEnabled(bool enable)
{
    if (enable == m_isEnabled)
        return;

    m_isEnabled = enable;
    Invalidate();
}



bool ImageButton::IsEnabled() const
{
    return m_isEnabled;
}



void ImageButton::SetMessage(std::unique_ptr<BMessage> msg)
{
    m_clickMessage = std::move(msg);
}



BMessage* ImageButton::Message() const
{
    return m_clickMessage.get();
}



void ImageButton::SetClickable(bool clickable)
{
    m_isClickable = clickable;
}



bool ImageButton::IsClickable() const
{
    return m_isClickable;
}



status_t ImageButton::SetMargin(float width, float height)
{
    m_marginWidth = width;
    m_marginHeight = height;
    return B_OK;
}



void ImageButton::GetMargin(float* width, float* height)
{
    *width = m_marginWidth;
    *height = m_marginHeight;
}
