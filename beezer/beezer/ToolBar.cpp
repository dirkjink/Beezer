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

#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/Window.hpp>

#include <beezer/DrawUtils.hpp>
#include <beezer/ImageButton.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/ToolBar.hpp>
#include <beezer/UIConstants.hpp>



ToolBar::ToolBar(gfx::Rect frame, const char* name, const gfx::Color& backColor)
    : BView(frame, name, BResizingMode{BHorizontalFollow::LeftRight, BVerticalFollow::Top},
            BViewFlag::WillDraw),
      m_finalSep(NULL),
      m_finalSepEdge(NULL),
      m_isEnabled(true),
      m_isHidden(false),
      m_ptToDraw{mk_Border, mk_Border},
      m_nButtons(0),
      m_nSeparators(0L),
      m_horizGap((int32)mk_horizSpacing),
      m_vertGap((int32)mk_vertSpacing),
      m_unHiddenHeight(frame.Height() - mk_vertSpacing),
      m_backColor(backColor)
{
    // NewGUI port: the colors are known at once (Haiku's version set them when attached), the
    // separators need them before
    SetViewColor(m_backColor);
    m_lightEdge = K_WHITE_COLOR;
    m_darkEdge1 = OffsetColor(TintColor(m_backColor, kDarken1Tint), -10);
    m_darkEdge2 = TintColor(m_backColor, kDarken2Tint);
    m_darkEdge3 = TintColor(m_backColor, kDarken3Tint);
}



ToolBar::~ToolBar()
{
}



void ToolBar::AttachedToWindow()
{
    SetViewColor(m_backColor);
    _inherited::AttachedToWindow();
}



ImageButton* ToolBar::AddItem(std::unique_ptr<ImageButton> button)
{
    if (!button)
        return NULL;

    ImageButton* added = button.get();
    m_nButtons++;
    m_buttonList.AddItem((void*)added);
    AddChild(std::move(button));
    added->MoveTo(m_ptToDraw);
    m_ptToDraw.x += added->Frame().Width() + static_cast<float>(m_horizGap);
    return added;
}



void ToolBar::Draw(DrawContext& context)
{
    RenderEdges(context.canvas);
}



void ToolBar::RenderEdges(gfx::Canvas& canvas)
{
    const gfx::Rect bounds(Bounds());
    const float right = bounds.x1 - 1;
    const float bottom = bounds.y1 - 1;
    const gfx::Color midCol = OffsetColor(m_darkEdge1, 20);
    const gfx::Color midColDark = m_darkEdge2;

    float rightLimit;
    if (m_isHidden == false && _prefs_interface.FindBoolDef(kPfFullLengthBars, false) == false)
        rightLimit = m_ptToDraw.x - 3;
    else
        rightLimit = right;

    // Draw the dark borders first
    DrawPixelLine(canvas, 0, bottom, right, bottom, midColDark);
    DrawPixelLine(canvas, 0, bottom - 1, rightLimit, bottom - 1, midCol);

    // Draw the light edges
    DrawPixelLine(canvas, 0, 0, 0, bottom - 1, m_lightEdge);
    DrawPixelLine(canvas, 0, 0, rightLimit, 0, m_lightEdge);
}



BView* ToolBar::AddSeparatorView(float x, float top, float bottomInset, const gfx::Color& color, const char* name)
{
    // A view one pixel wide from top to the bottom less bottomInset (Haiku's inclusive frames)
    auto view = std::make_unique<BView>(gfx::Rect{x, top, x + 1, Bounds().y1 - bottomInset}, name,
                                        kFollowLeftTop, BViewFlag::WillDraw);
    view->SetViewColor(color);
    BView* added = view.get();
    AddChild(std::move(view));
    return added;
}



float ToolBar::AddSeparatorItem(bool finalSeparator)
{
    const gfx::Color midCol = OffsetColor(m_darkEdge1, 20);
    float xPt = m_ptToDraw.x;

    BView* sepViewEdge1 = AddSeparatorView(m_ptToDraw.x, 1, 2, midCol, "Toolbar:Separator");
    m_ptToDraw.x++;

    BView* sepView = AddSeparatorView(m_ptToDraw.x, 0, 1, m_darkEdge2, "ToolBar:Separator");
    m_ptToDraw.x++;

    if (finalSeparator == false)
    {
        BView* sepViewEdge2 = AddSeparatorView(m_ptToDraw.x, 0, 1, m_lightEdge, "ToolBar:SeparatorEdge");
        m_ptToDraw.x++;
        m_separatorList.AddItem((void*)sepViewEdge2);
    }

    if (finalSeparator)
    {
        m_finalSepEdge = sepViewEdge1;
        m_finalSep = sepView;

        // If full length bars are needed by user then hide the final separators
        if (_prefs_interface.FindBoolDef(kPfFullLengthBars, false) == true)
        {
            m_finalSepEdge->Hide();
            m_finalSep->Hide();
        }
    }

    m_separatorList.AddItem((void*)sepView);
    m_separatorList.AddItem((void*)sepViewEdge1);

    m_ptToDraw.x ++;
    return xPt;        // Return the floating-point x coordinate
}



gfx::Rect ToolBar::InnerFrame()
{
    gfx::Rect bounds(Bounds());
    return {bounds.x0, bounds.y0, bounds.x0 + m_ptToDraw.x, bounds.y1};
}



void ToolBar::MouseDown(gfx::Point point)
{
    // Right click detection
    const BMessage* message = Window()->CurrentMessage();
    if (message != NULL && message->GetInt32("buttons", 0) == 2)
        Toggle();

    _inherited::MouseDown(point);
}



void ToolBar::Toggle()
{
    int32 buttonCount = m_buttonList.CountItems();
    int32 seperatorCount = m_separatorList.CountItems();
    if (!m_isHidden)
    {
        for (int32 i = 0L; i < buttonCount; i++)
            ((ImageButton*)m_buttonList.ItemAtFast(i))->Hide();

        for (int32 i = 0L; i < seperatorCount; i++)
            ((BView*)m_separatorList.ItemAtFast(i))->Hide();

        ResizeBy(0, -m_unHiddenHeight);
    }
    else
    {
        for (int32 i = 0L; i < buttonCount; i++)
            ((ImageButton*)m_buttonList.ItemAtFast(i))->Show();

        for (int32 i = 0L; i < seperatorCount; i++)
            ((BView*)m_separatorList.ItemAtFast(i))->Show();

        ResizeBy(0, m_unHiddenHeight);
    }

    m_isHidden = !m_isHidden;
    Invalidate();

    // Inform the window about our state change
    BMessage notifierMessage(M_TOOLBAR_TOGGLED);
    (void)notifierMessage.AddBool(kHidden, m_isHidden);
    (void)notifierMessage.AddFloat(kBarHeight, m_unHiddenHeight);
    (void)Window()->PostMessage(notifierMessage);
}



bool ToolBar::IsShown() const
{
    return !m_isHidden;
}



void ToolBar::SetEnabled(bool enable)
{
    if (m_isEnabled == enable)
        return;

    m_isEnabled = enable;
    int32 buttonCount = m_buttonList.CountItems();
    for (int32 i = 0L; i < buttonCount; i++)
        ((ImageButton*)m_buttonList.ItemAtFast(i))->SetEnabled(m_isEnabled);
}



bool ToolBar::IsEnabled() const
{
    return m_isEnabled;
}



float ToolBar::Height() const
{
    if (m_isHidden)
        return Frame().Height() - static_cast<float>(m_vertGap);
    else
        return Frame().Height();
}



void ToolBar::Redraw()
{
    // Called when preferences have changed
    if (m_finalSepEdge == NULL || m_finalSep == NULL)
        return;

    // If full length bars are needed by user then hide the final separators
    if (_prefs_interface.FindBoolDef(kPfFullLengthBars, false) == true)
    {
        m_finalSepEdge->Hide();
        m_finalSep->Hide();
    }
    else
    {
        m_finalSepEdge->Show();
        m_finalSep->Show();
    }

    Invalidate();
}
