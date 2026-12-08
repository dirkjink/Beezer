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

#include <String.h>

#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/Window.hpp>

#include <cmath>

#include <libbeezer/AppUtils.hpp>
#include <beezer/BarberPole.hpp>
#include <beezer/BeezerStringView.hpp>
#include <beezer/DrawUtils.hpp>
#include <beezer/InfoBar.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/UIConstants.hpp>



InfoBar::InfoBar(gfx::Rect frame, const char* name, const gfx::Color& backColor)
    : BView(frame, name, BResizingMode{BHorizontalFollow::LeftRight, BVerticalFollow::Top}, BViewFlag::WillDraw),
      m_finalSep(NULL),
      m_finalSepEdge(NULL),
      m_filesStr(NULL),
      m_bytesStr(NULL),
      m_barberPole(NULL),
      m_isHidden(false),
      m_horizGap((int32)mk_horizSpacing),
      m_vertGap((int32)mk_vertSpacing),
      m_filesTotal(0L),
      m_selectedFiles(0L),
      m_finalX(0),
      m_unHiddenHeight(frame.Height() - mk_vertSpacing),
      m_totalBytes(0),
      m_selectedBytes(0),
      m_backColor(backColor)
{
    SetViewColor(m_backColor);
    m_lightEdge = K_WHITE_COLOR;
    m_darkEdge1 = OffsetColor(TintColor(m_backColor, kDarken1Tint), -10);
    m_darkEdge2 = TintColor(m_backColor, kDarken2Tint);
    m_darkEdge3 = TintColor(m_backColor, kDarken3Tint);
}



InfoBar::~InfoBar()
{
}



void InfoBar::AttachedToWindow()
{
    BView::AttachedToWindow();
    if (m_barberPole != NULL)
        return;

    // NewGUI port: Haiku's frames are inclusive (right = left + width - 1), NewGUI's not
    const gfx::Rect bounds = Bounds();
    auto barberPole = std::make_unique<BarberPole>(gfx::Rect{(float)m_horizGap + 6, (float)m_vertGap, 1,
                                                              bounds.Height() - static_cast<float>(m_vertGap) + 1},
                                                    "InfoBar:BarberPole");
    m_barberPole = barberPole.get();
    AddChild(std::move(barberPole));

    FontHeight fntHt;
    GetFontHeight(&fntHt);
    float normFontHeight = fntHt.ascent + fntHt.descent + fntHt.leading + 2.0f;

    // Use realistic maximums for now, later figure a way to resize this dynamically
    float oneX = StringWidth(str(S_INFOBAR_FILES)) + StringWidth(str(S_OF))
                 + 2 * StringWidth(" 9999999");    // 99 million files
    float twoX = StringWidth(str(S_INFOBAR_BYTES)) + StringWidth(str(S_OF)) + StringWidth("(100%)")
                 + 2 * StringWidth(" 1099511627776"); // 1 TB

    const float top = std::floor(bounds.Height() / 2 - normFontHeight / 2 - 1);
    const float bottom = std::ceil(bounds.Height() / 2 - normFontHeight / 2 + normFontHeight) + 1;
    const float filesLeft = m_barberPole->Frame().x1 + static_cast<float>(m_horizGap) + 6;
    auto filesStr = std::make_unique<BeezerStringView>(gfx::Rect{filesLeft, top, filesLeft + std::ceil(oneX), bottom},
                                                       "InfoBar:FilesStr", str(S_INFOBAR_FILES));
    m_filesStr = filesStr.get();
    AddChild(std::move(filesStr));
    m_filesStr->SendMouseEventsTo(this);
    UpdateFilesDisplay(0L, 0L, true);
    AddSeparatorItem(m_filesStr->Frame().x1, false);

    const float bytesLeft = m_filesStr->Frame().x1 + static_cast<float>(m_horizGap) + 6;
    auto bytesStr = std::make_unique<BeezerStringView>(gfx::Rect{bytesLeft, top, bytesLeft + std::ceil(twoX), bottom},
                                                       "InfoBar:BytesStr", str(S_INFOBAR_BYTES));
    m_bytesStr = bytesStr.get();
    AddChild(std::move(bytesStr));
    m_bytesStr->SendMouseEventsTo(this);
    UpdateBytesDisplay(0L, 0L, true);
    AddSeparatorItem(m_filesStr->Frame().x1 + static_cast<float>(m_horizGap) + 6 + std::ceil(twoX), true);
}



void InfoBar::UpdateFilesDisplay(int32 selectedCount, int32 totalCount, bool setTotalCount)
{
    if (setTotalCount == true)
        m_filesTotal = totalCount;

    m_selectedFiles = selectedCount;
    UpdateBy(0, 0);
}



void InfoBar::UpdateBytesDisplay(int64 selectedBytes, int64 totalBytes, bool setTotalBytes)
{
    if (setTotalBytes == true)
        m_totalBytes = totalBytes;

    m_selectedBytes = selectedBytes;
    UpdateBy(0, 0);
}



void InfoBar::UpdateBy(int32 countBy, int64 bytesBy)
{
    m_selectedFiles += countBy;
    m_selectedBytes += bytesBy;
    if (m_filesStr == NULL || m_bytesStr == NULL)
        return;

    BString files;
    files << str(S_INFOBAR_FILES) << m_selectedFiles << " " << str(S_OF) << " " << m_filesTotal;
    m_filesStr->SetText(files.String());

    const int percent = m_totalBytes > 0 ? (int)(static_cast<double>(m_selectedBytes) / static_cast<double>(m_totalBytes) * 100) : 0;
    BString bytes;
    bytes << str(S_INFOBAR_BYTES) << m_selectedBytes << " " << str(S_OF) << " " << m_totalBytes
          << " (" << (int32)percent << "%)";
    m_bytesStr->SetText(bytes.String());
}



void InfoBar::Draw(DrawContext& context)
{
    RenderEdges(context.canvas);
}



void InfoBar::RenderEdges(gfx::Canvas& canvas)
{
    const gfx::Rect bounds(Bounds());
    const float right = bounds.x1 - 1;
    const float bottom = bounds.y1 - 1;
    const gfx::Color midCol = OffsetColor(m_darkEdge1, 20);
    const gfx::Color midColDark = m_darkEdge2;

    float rightLimit;
    if (m_isHidden == false && _prefs_interface.FindBoolDef(kPfFullLengthBars, false) == false)
        rightLimit = m_finalX - 2;
    else
        rightLimit = right;

    // Draw the dark borders first
    DrawPixelLine(canvas, 0, bottom, right, bottom, midColDark);
    DrawPixelLine(canvas, 0, bottom - 1, rightLimit, bottom - 1, midCol);

    // Draw the light edges
    DrawPixelLine(canvas, 0, 0, 0, bottom - 1, m_lightEdge);
    DrawPixelLine(canvas, 0, 0, rightLimit, 0, m_lightEdge);
}



void InfoBar::MouseDown(gfx::Point point)
{
    // Right click detection
    const BMessage* message = Window()->CurrentMessage();
    if (message != NULL && message->GetInt32("buttons", 0) == 2)
        Toggle();

    BView::MouseDown(point);
}



void InfoBar::Toggle()
{
    int32 separatorCount = m_separatorList.CountItems();
    if (!m_isHidden)
    {
        m_barberPole->Hide();
        for (int32 i = 0L; i < separatorCount; i++)
            ((BView*)m_separatorList.ItemAtFast(i))->Hide();

        ResizeBy(0, -m_unHiddenHeight);
    }
    else
    {
        if (m_barberPole->IsAnimating())
            m_barberPole->Show();

        for (int32 i = 0L; i < separatorCount; i++)
            ((BView*)m_separatorList.ItemAtFast(i))->Show();

        ResizeBy(0, m_unHiddenHeight);
    }

    m_isHidden = !m_isHidden;
    Invalidate();

    // Inform the window about our state change
    BMessage notifierMessage(M_INFOBAR_TOGGLED);
    (void)notifierMessage.AddBool(kHidden, m_isHidden);
    (void)notifierMessage.AddFloat(kBarHeight, m_unHiddenHeight);
    (void)Window()->PostMessage(notifierMessage);
}



BView* InfoBar::AddSeparatorView(float x, float top, float bottomInset, const gfx::Color& color, const char* name)
{
    auto view = std::make_unique<BView>(gfx::Rect{x, top, x + 1, Bounds().y1 - bottomInset}, name,
                                        kFollowLeftTop, BViewFlag::WillDraw);
    view->SetViewColor(color);
    BView* added = view.get();
    AddChild(std::move(view));
    return added;
}



void InfoBar::AddSeparatorItem(float x, bool finalSeparator)
{
    const gfx::Color midCol = OffsetColor(m_darkEdge1, 20);
    BView* sepViewEdge1 = AddSeparatorView(x, 1, 2, midCol, "Infobar:Separator");
    x++;
    BView* sepView = AddSeparatorView(x, 0, 1, m_darkEdge2, "InfoBar:Separator");
    x++;

    if (finalSeparator == false)
    {
        BView* sepViewEdge2 = AddSeparatorView(x, 0, 1, m_lightEdge, "InfoBar:SeparatorEdge");
        x++;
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

    x ++;
    if (finalSeparator)
        m_finalX = x;
}



bool InfoBar::IsShown() const
{
    return !m_isHidden;
}



BarberPole* InfoBar::LoadIndicator() const
{
    return m_barberPole;
}



float InfoBar::Height() const
{
    if (m_isHidden)
        return Frame().Height() - static_cast<float>(m_vertGap);
    else
        return Frame().Height();
}



void InfoBar::Redraw()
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
