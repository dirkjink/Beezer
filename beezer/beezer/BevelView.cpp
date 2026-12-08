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

#include <libngui/Palette.hpp>

#include <beezer/BevelView.hpp>
#include <beezer/DrawUtils.hpp>
#include <beezer/UIConstants.hpp>


BevelView::BevelView(gfx::Rect frame, const char* name, BevelType bevelMode, BResizingMode resizeMask,
                     BViewFlags flags)
    : BView(frame, name, resizeMask, flags | BViewFlag::WillDraw | BViewFlag::FrameEvents),
      m_bevelType(bevelMode),
      m_edgeThickness(btNoBevelThickness)
{
    SetColors(K_BACKGROUND_COLOR);
}



void BevelView::SetColors(const gfx::Color& backColor)
{
    // Set up colors and edges
    switch (m_bevelType)
    {
        case btDeep: case btInset:
            m_darkEdge1 = TintColor(backColor, kDarken2Tint);
            m_darkEdge2 = TintColor(backColor, kDarken3Tint);
            m_lightEdge = K_WHITE_COLOR;
            m_edgeThickness = m_bevelType == btInset ? btInsetThickness : btDeepThickness;
            break;

        case btOutset:
            m_darkEdge1 = K_WHITE_COLOR;
            m_darkEdge2 = TintColor(backColor, kDarken3Tint);
            m_lightEdge = TintColor(backColor, kDarken2Tint);
            m_edgeThickness = btOutsetThickness;
            break;

        case btBulge:
            m_lightEdge = TintColor(backColor, kDarken3Tint);
            m_darkEdge2 = TintColor(backColor, kDarken2Tint);
            m_darkEdge1 = TintColor(backColor, kLighten1Tint);
            m_edgeThickness = btBulgeThickness;
            break;

        case btNoBevel:
            break;
    }
}



void BevelView::Draw(DrawContext& context)
{
    gfx::Canvas& canvas = context.canvas;
    const gfx::Rect bounds = Bounds();
    const float right = bounds.x1 - 1;
    const float bottom = bounds.y1 - 1;

    // Draw the edges based on the type of edge specified
    switch (m_bevelType)
    {
        case btNoBevel:
            break;

        case btDeep: case btBulge:
        {
            DrawPixelRect(canvas, 1, 1, right - 1, bottom - 1, m_darkEdge2);
            DrawPixelLine(canvas, 0, 0, right, 0, m_darkEdge1);
            DrawPixelLine(canvas, 0, 0, 0, bottom, m_darkEdge1);
            DrawPixelLine(canvas, right, 0, right, bottom, m_lightEdge);
            DrawPixelLine(canvas, 0, bottom, right, bottom, m_lightEdge);
            break;
        }

        case btInset: case btOutset:
        {
            DrawPixelRect(canvas, 0, 0, right, bottom,
                          m_bevelType == btInset ? m_lightEdge : OffsetColor(m_lightEdge, 30));
            DrawPixelLine(canvas, 0, 0, right, 0, m_darkEdge1);
            DrawPixelLine(canvas, 0, 0, 0, bottom, m_darkEdge1);
            break;
        }
    }
}



void BevelView::FrameResized(float newWidth, float newHeight)
{
    // The edges move with the size
    Invalidate();
    BView::FrameResized(newWidth, newHeight);
}



float BevelView::EdgeThickness() const
{
    return m_edgeThickness;
}



void BevelView::AttachedToWindow()
{
    if (Parent())
    {
        const gfx::Color parentColor = Parent()->ViewColor().value_or(K_BACKGROUND_COLOR);
        SetViewColor(parentColor);
        SetColors(parentColor);
    }

    BView::AttachedToWindow();
}
