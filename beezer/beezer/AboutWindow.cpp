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

#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Bitmap.hpp>
#include <libngui/Font.hpp>
#include <libngui/Message.hpp>
#include <libngui/gfx/LinearGradient.hpp>

#include <chrono>
#include <cmath>

#include <beezer/AboutWindow.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/ImageLoader.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/UIConstants.hpp>



MarqueeView::MarqueeView(gfx::Rect frame, const char* name, gfx::Rect textRect, BResizingMode resizeMask,
                         BViewFlags flags)
    : BTextView(frame, name, textRect, resizeMask, flags)
{
}



void MarqueeView::Draw(DrawContext& context)
{
    BTextView::Draw(context);

    // The text fades in at the top: from the background color to transparent
    const gfx::Rect bounds = Bounds();
    const gfx::Color background = ViewColor().value_or(K_WHITE_COLOR);
    gfx::Color clear = background;
    clear.a = 0;
    const gfx::GradientStop stops[] = {{0.0f, background}, {1.0f, clear}};
    auto gradient = gfx::LinearGradient::Create({bounds.x0, bounds.y0}, {bounds.x0, bounds.y0 + 12}, stops);
    if (!gradient)
        return;
    gfx::Paint fade;
    fade.gradient = *gradient;
    context.canvas.FillRect({bounds.x0, bounds.y0, bounds.x1, bounds.y0 + 12}, fade);
}



AboutWindow::AboutWindow(const std::string& compileTimeStr)
    : BWindow(gfx::Rect{0, 0, 320, 375}, str(S_ABOUT_TITLE), BWindowLook::Modal, BWindowFeel::ModalApp,
              // NewGUI has no B_NOT_MINIMIZABLE (a modal window has no minimize button anyway)
              BWindowFlag::NotZoomable | BWindowFlag::NotResizable),
      m_backView(NULL),
      m_textView(NULL),
      m_endY(0)
{
    const gfx::Rect bounds(Bounds());
    auto backView = std::make_unique<BView>(bounds, "AboutWindow:BackView", kFollowAll, BViewFlag::WillDraw);
    m_backView = backView.get();
    AddChild(std::move(backView));

    // NewGUI port: the picture is a file (data/images, Haiku's version had it as a resource); without
    // it the credits scroll on the panel's color (Haiku's version told the user and closed)
    if (std::shared_ptr<BBitmap> titleBmp = LoadPng(ImageDirectory() / "AboutBox.png"))
    {
        m_backView->SetViewColor(K_WHITE_COLOR);
        m_backView->SetViewBitmap(*titleBmp);
    }
    else
        m_backView->SetViewUIColor(BColorWhich::PanelBackground);

    auto textView = std::make_unique<MarqueeView>(gfx::Rect{15, 130, bounds.x1 - 15, bounds.y1 - 45},
                                                  "AboutWindow:CreditsView",
                                                  gfx::Rect{0, 0, bounds.x1 - 2 * 15 - 5, 0}, kFollowLeftTop);
    m_textView = textView.get();
    m_backView->AddChild(std::move(textView));

    m_textView->SetStylable(true);
    m_textView->MakeSelectable(false);
    m_textView->MakeEditable(false);
    m_textView->SetAlignment(BHorizontalAlignment::Center);
    m_textView->SetViewColor(m_backView->ViewColor().value_or(K_WHITE_COLOR));
    const BFont plain = BFont::Plain();
    m_textView->SetFontAndColor(&plain, kFontAll, &K_BLACK_COLOR);

    // Calculate no of '\n's to leave to make the text go to the bottom, calculate the no. of lines
    FontHeight fntHt;
    m_textView->GetFontHeight(&fntHt);
    int32 noOfLines = (int32)(m_textView->Frame().Height() / (fntHt.ascent + fntHt.descent + fntHt.leading));
    for (int32 i = 0; i < (int32)noOfLines; i++)
        m_lineFeeds << "\n";

    BString formatStr = str(S_ABOUT_STRING);
#ifdef DEBUG
    formatStr.ReplaceAll("$DEBUG_BUILD$", str(S_DEBUG_RELEASE));
#else
    formatStr.ReplaceAll("$DEBUG_BUILD$", str(S_PUBLIC_RELEASE));
#endif
    formatStr.ReplaceAll("$BUILD_DATE$", compileTimeStr.c_str());
    formatStr.ReplaceAll("$S_PROGRAMMING$", str(S_ABOUT_PROGRAMMING));
    formatStr.ReplaceAll("$S_CREDITS$", str(S_ABOUT_CREDITS));
    formatStr.ReplaceAll("$S_COLUMN_LIST_VIEW$", str(S_ABOUT_COLUMN_LIST_VIEW));
    formatStr.ReplaceAll("$S_SPLITPANE$", str(S_ABOUT_SPLITPANE));
    formatStr.ReplaceAll("$S_URLVIEW$", str(S_ABOUT_URLVIEW));
    formatStr.ReplaceAll("$S_BESHARE$", str(S_ABOUT_BESHARE));
    formatStr.ReplaceAll("$S_7ZIP$", str(S_ABOUT_7ZIP));
    formatStr.ReplaceAll("$S_DOC_UPDATES$", str(S_ABOUT_DOC_UPDATES));
    formatStr.ReplaceAll("$S_LEGAL_MUMBO_JUMBO$", str(S_ABOUT_LEGAL_MUMBO_JUMBO));
    formatStr.ReplaceAll("$S_DISCLAIMER$", str(S_ABOUT_DISCLAIMER));
    formatStr.ReplaceAll("$S_SPECIAL_THANKS$", str(S_ABOUT_SPECIAL_THANKS));

    m_textView->SetText(m_lineFeeds.String());
    m_textView->Insert(m_lineFeeds.Length(), formatStr.String());

    const char* subHeadings[] =
    {
        str(S_ABOUT_PROGRAMMING),
        str(S_ABOUT_COLUMN_LIST_VIEW),
        str(S_ABOUT_SPLITPANE),
        str(S_ABOUT_URLVIEW),
        str(S_ABOUT_BESHARE),
        str(S_ABOUT_7ZIP),
        str(S_ABOUT_DOC_UPDATES),
        str(S_ABOUT_DISCLAIMER)
    };
    const char* mainHeadings[] =
    {
        str(S_ABOUT_CREDITS),
        str(S_ABOUT_LEGAL_MUMBO_JUMBO),
        str(S_ABOUT_SPECIAL_THANKS)
    };

    // Search and color sub headings, then main headings
    BString temp(m_textView->Text().data(), static_cast<int32>(m_textView->Text().size()));
    for (const char* heading : subHeadings)
        if (int32 strt = temp.FindFirst(heading); strt != B_ERROR)
            m_textView->SetFontAndColor(strt, strt + (int32)strlen(heading), &plain, kFontAll, &K_ABOUT_SUB_HEADING);
    for (const char* heading : mainHeadings)
        if (int32 strt = temp.FindFirst(heading); strt != B_ERROR)
            m_textView->SetFontAndColor(strt, strt + (int32)strlen(heading), &plain, kFontAll, &K_ABOUT_MAIN_HEADING);

    // The credits start again when their end has scrolled past the window's bottom
    m_endY = m_textView->PointAt(m_textView->TextLength() - 1).y + bounds.Height();

    // Center window on-screen
    CenterOnScreen();

    m_scroller = std::make_unique<BMessageRunner>(BMessenger(this), BMessage(M_SCROLL_CREDITS),
                                                  std::chrono::microseconds(K_SCROLL_DELAY));
}



AboutWindow::~AboutWindow()
{
    m_scroller.reset();
    (void)AppMessenger().SendMessage(M_CLOSE_ABOUT);
}



MarqueeView* AboutWindow::CreditsView() const
{
    return m_textView;
}



void AboutWindow::MessageReceived(BMessage* message)
{
    if (message->what == M_SWITCH_WINDOW)
    {
        // NewGUI port: the application asks it to come to the front
        Activate(true);
        return;
    }

    if (message->what != M_SCROLL_CREDITS)
    {
        BWindow::MessageReceived(message);
        return;
    }

    // Control the scrolling view
    m_textView->ScrollBy(0, 1);
    if (m_textView->Bounds().y1 > m_endY)
        m_textView->ScrollTo({0, 0});
}



void AboutWindow::DispatchMessage(BMessage* message, BHandler* handler)
{
    switch (message->what)
    {
        case kKeyDown: case kMouseDown:
        {
            // A click or a key closes the window; Quit() ends the loop after this message
            Quit();
            return;
        }
        default:
            break;
    }

    BWindow::DispatchMessage(message, handler);
}
