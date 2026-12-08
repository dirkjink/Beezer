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
#include <libngui/Font.hpp>
#include <libngui/GroupLayout.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/PopUpMenu.hpp>

#include <cmath>

#include <beezer/AppConstants.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/ImageButton.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/RecentMgr.hpp>
#include <beezer/StartupWindow.hpp>
#include <beezer/ToolsMenu.hpp>
#include <beezer/UIConstants.hpp>



HeadingView::HeadingView(const char* name, const char* text, const gfx::Color& color)
    : BView(name, BViewFlag::WillDraw),
      m_text(text),
      m_color(color)
{
    SetFont(BFont::Bold());
    SetViewUIColor(BColorWhich::PanelBackground);
}



void HeadingView::Draw(DrawContext& context)
{
    FontHeight height;
    GetFontHeight(&height);
    const float y = std::floor((Bounds().Height() - (height.ascent + height.descent)) / 2.0f + height.ascent);
    Look().DrawLabel(context, m_text, Palette::Current().Get(BColorWhich::PanelBackground), {},
                     gfx::Point{0, y}, &m_color);
}



void HeadingView::GetPreferredSize(float* width, float* height)
{
    FontHeight fontHeight;
    GetFontHeight(&fontHeight);
    *width = std::ceil(StringWidth(m_text));
    *height = std::ceil(fontHeight.ascent + fontHeight.descent + fontHeight.leading);
}



const std::string& HeadingView::Text() const
{
    return m_text;
}



namespace {


// A line one pixel high in \a color, across the window
std::unique_ptr<BView> SeparatorLine(const char* name, const gfx::Color& color)
{
    auto view = std::make_unique<BView>(name, BViewFlag::WillDraw);
    view->SetViewColor(color);
    view->SetExplicitMinSize({0, 1});
    view->SetExplicitMaxSize({kSizeUnlimited, 1});
    return view;
}


} // namespace



StartupWindow::StartupWindow(RecentMgr* recentMgr, bool startup)
    : BWindow(gfx::Rect{10, 10, 11, 101}, K_APP_TITLE, BWindowLook::Titled,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      m_recentMgr(recentMgr),
      m_wantsToShow(false)
{
    auto heading = std::make_unique<HeadingView>("StartupWindow:HeadingView", str(S_WELCOME_TO),
                                                 K_STARTUP_MAIN_HEADING);
    m_headingView = heading.get();

    const gfx::Color background = Palette::Current().Get(BColorWhich::PanelBackground);
    auto sepViewLiteEdge = SeparatorLine("StartupWindow:SepViewLiteEdge", TintColor(background, kDarken2Tint));
    auto sepViewDarkEdge = SeparatorLine("StartupWindow:SepViewDarkEdge", K_WHITE_COLOR);

    BitmapPool* _bmps = _glob_bitmap_pool;
    auto button = [&](const char* name, int text, SharedBitmap icon, uint32 command)
    {
        auto created = std::make_unique<ImageButton>(name, str(text), std::move(icon), nullptr,
                                                     std::make_unique<BMessage>(command), false, background,
                                                     kBelowIcon, false, true, true);
        // NewGUI port: at least the toolbar's width, more if the label needs it
        float width, height;
        created->GetPreferredSize(&width, &height);
        created->SetExplicitMinSize({std::fmax(K_TOOLBAR_WIDTH, width), kSizeUnset});
        return created;
    };
    auto createBtn = button("StartupWindow:New", S_TOOLBAR_NEW, _bmps->m_tbarNewBmp, M_FILE_NEW);
    auto openBtn = button("StartupWindow:Open", S_TOOLBAR_OPEN, _bmps->m_tbarOpenBmp, M_FILE_OPEN);
    auto openRecentBtn = button("StartupWindow:OpenRecent", S_TOOLBAR_OPEN_RECENT, _bmps->m_tbarOpenRecentBmp,
                                M_FILE_OPEN_RECENT);
    auto toolsBtn = button("StartupWindow:Tools", S_TOOLBAR_TOOLS, _bmps->m_tbarToolsBmp, M_TOOLS_LIST);
    auto prefsBtn = button("StartupWindow:Prefs", S_TOOLBAR_PREFS, _bmps->m_tbarPrefsBmp, M_EDIT_PREFERENCES);
    m_createBtn = createBtn.get();
    m_openBtn = openBtn.get();
    m_openRecentBtn = openRecentBtn.get();
    m_toolsBtn = toolsBtn.get();
    m_prefsBtn = prefsBtn.get();

    BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
        .AddStrut(5)
        .AddGroup(BOrientation::Horizontal)
            .AddGlue()
            .Add(std::move(heading))
            .AddGlue()
        .End()
        .AddStrut(5)
        .Add(std::move(sepViewLiteEdge), 0)
        .Add(std::move(sepViewDarkEdge), 0)
        .AddStrut(5)
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(createBtn))
            .Add(std::move(openBtn))
            .Add(std::move(openRecentBtn))
            .Add(std::move(toolsBtn))
            .Add(std::move(prefsBtn))
            .SetInsets(5, 5, 5, 5)
        .End();

    // Setup the tooltips
    m_createBtn->SetToolTip(str(S_BUBBLEHELP_NEW));
    m_openBtn->SetToolTip(str(S_BUBBLEHELP_OPEN));
    m_openRecentBtn->SetToolTip(str(S_BUBBLEHELP_OPEN_RECENT));
    m_prefsBtn->SetToolTip(str(S_BUBBLEHELP_PREFS));
    m_toolsBtn->SetToolTip(str(S_BUBBLEHELP_TOOLS));

    // NewGUI port: the window starts at the size the layout prefers (Haiku's grew from its tiny frame
    // to the buttons' explicit minimum width, which is less than "Preferences" needs)
    ResizeToPreferred();

    // Center window on-screen
    CenterOnScreen();

    // Restore from prefs
    if (_prefs_windows.FindBoolDef(kPfWelcomeWnd, true))
    {
        if (auto frame = _prefs_windows.FindRect(kPfWelcomeWndFrame))
        {
            MoveTo({frame->x0, frame->y0});
            ResizeTo(frame->Width(), frame->Height());
        }
    }

    int8 startupAction = _prefs_misc.FindInt8Def(kPfStartup, 0);
    if (startupAction == 0 || startup == false)
        m_wantsToShow = true;
    else if (startupAction == 1)
        (void)AppMessenger().SendMessage(M_FILE_NEW);
    else if (startupAction == 2)
        (void)AppMessenger().SendMessage(M_FILE_OPEN);
}



bool StartupWindow::WantsToShow() const
{
    return m_wantsToShow;
}



bool StartupWindow::QuitRequested()
{
    if (_prefs_windows.FindBoolDef(kPfWelcomeWnd, true))
        (void)_prefs_windows.SetRect(kPfWelcomeWndFrame, Frame());

    return BWindow::QuitRequested();
}



StartupWindow::~StartupWindow()
{
    (void)AppMessenger().SendMessage(M_CLOSE_STARTUP);
}



void StartupWindow::ShowMenuBelow(std::unique_ptr<BPopUpMenu> menu, ImageButton* button)
{
    // At the left bottom corner of the button; the menu is destroyed when it closed
    const gfx::Rect frame = button->Frame();
    const gfx::Point screenPt = ConvertToScreen(gfx::Point{frame.x0, frame.y1});
    BPopUpMenu::GoOptions options;
    options.autoInvoke = true;
    (void)BPopUpMenu::Go(std::move(menu), screenPt, options);
}



void StartupWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_FILE_OPEN: case M_FILE_NEW: case M_EDIT_PREFERENCES:
        {
            (void)AppMessenger().SendMessage(*message);
            break;
        }

        case kSimpleData:
        {
            // Files dropped on the window are opened (NewGUI: their paths in "paths")
            if (message->WasDropped() && message->HasData("paths"))
            {
                BMessage refs(*message);
                refs.what = kRefsReceived;
                (void)AppMessenger().SendMessage(refs);
            }
            break;
        }

        case M_FILE_OPEN_RECENT:
        {
            ShowMenuBelow(m_recentMgr->BuildPopUpMenu(NULL, "refs", AppMessenger()), m_openRecentBtn);
            break;
        }

        case M_TOOLS_LIST:
        {
            ShowMenuBelow(BuildToolsPopUpMenu(), m_toolsBtn);
            break;
        }

        case M_UPDATE_RECENT:
        {
            // this isn't needed as we can always call BuildPopUpMenu() not a big deal, but i have
            // provided for the future where we may be in a situation where we may not control the
            // showing of the context menu in which case we will need to update it every time a change is
            // made, this is completely useless for the time being -- but its better implemented this way
            // If this need to be implemented also see  Beezer::MessageReceived()'s M_UPDATE_RECENT case.
            break;
        }

        default:
            BWindow::MessageReceived(message);
    }
}
