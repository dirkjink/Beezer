/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include <beezer/startup_window.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/image_button.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/tools_menu.hpp>
#include <beezer/ui_constants.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

HeadingView::HeadingView(const char* name, const char* text,
                         const gfx::Color& color)
    : BView(name, BViewFlag::WillDraw), text_(text), color_(color) {
  SetFont(BFont::Bold());
  SetViewUIColor(BColorWhich::PanelBackground);
}

void HeadingView::Draw(DrawContext& context) {
  FontHeight height{};
  GetFontHeight(&height);
  const float y = std::floor(
      ((Bounds().Height() - (height.ascent + height.descent)) / 2.0F) +
      height.ascent);
  Look().DrawLabel(context, text_,
                   Palette::Current().Get(BColorWhich::PanelBackground), {},
                   gfx::Point{.x = 0, .y = y}, &color_);
}

void HeadingView::GetPreferredSize(float* width, float* height) {
  FontHeight font_height{};
  GetFontHeight(&font_height);
  *width = std::ceil(StringWidth(text_));
  *height =
      std::ceil(font_height.ascent + font_height.descent + font_height.leading);
}

const std::string& HeadingView::text() const { return text_; }

namespace {

// A line one pixel high in \a color, across the window
std::unique_ptr<BView> separator_line(const char* name,
                                      const gfx::Color& color) {
  auto view = std::make_unique<BView>(name, BViewFlag::WillDraw);
  view->SetViewColor(color);
  view->SetExplicitMinSize({.w = 0, .h = 1});
  view->SetExplicitMaxSize({.w = kSizeUnlimited, .h = 1});
  return view;
}

}  // namespace

StartupWindow::StartupWindow(RecentMgr* recent_mgr, bool startup)
    : BWindow(gfx::Rect{.x0 = 10, .y0 = 10, .x1 = 11, .y1 = 101}, app_title,
              BWindowLook::Titled,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable |
                  BWindowFlag::AutoUpdateSizeLimits),
      recent_mgr_(recent_mgr) {
  auto heading = std::make_unique<HeadingView>(
      "StartupWindow:HeadingView", str(s_welcome_to), startup_main_heading);
  heading_view_ = heading.get();

  const gfx::Color background =
      Palette::Current().Get(BColorWhich::PanelBackground);
  auto sep_view_lite_edge = separator_line("StartupWindow:SepViewLiteEdge",
                                           TintColor(background, kDarken2Tint));
  auto sep_view_dark_edge =
      separator_line("StartupWindow:SepViewDarkEdge", white_color);

  BitmapPool* bmps = BitmapPool::current();
  auto button = [&](const char* name, int text, SharedBitmap icon,
                    uint32 command) {
    auto created = std::make_unique<ImageButton>(
        name, str(text), std::move(icon), nullptr,
        std::make_unique<BMessage>(command), false, background, below_icon,
        false, true, true);
    // NewGUI port: at least the toolbar's width, more if the label needs it
    float width = 0.0F;
    float height = 0.0F;
    created->GetPreferredSize(&width, &height);
    created->SetExplicitMinSize(
        {.w = std::fmax(toolbar_width, width), .h = kSizeUnset});
    return created;
  };
  auto create_btn = button("StartupWindow:New", s_toolbar_new,
                           bmps->tbar_new_bmp, msg_file_new);
  auto open_btn = button("StartupWindow:Open", s_toolbar_open,
                         bmps->tbar_open_bmp, msg_file_open);
  auto open_recent_btn =
      button("StartupWindow:OpenRecent", s_toolbar_open_recent,
             bmps->tbar_open_recent_bmp, msg_file_open_recent);
  auto tools_btn = button("StartupWindow:Tools", s_toolbar_tools,
                          bmps->tbar_tools_bmp, msg_tools_list);
  auto prefs_btn = button("StartupWindow:Prefs", s_toolbar_prefs,
                          bmps->tbar_prefs_bmp, msg_edit_preferences);
  create_btn_ = create_btn.get();
  open_btn_ = open_btn.get();
  open_recent_btn_ = open_recent_btn.get();
  tools_btn_ = tools_btn.get();
  prefs_btn_ = prefs_btn.get();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .AddStrut(5)
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .Add(std::move(heading))
      .AddGlue()
      .End()
      .AddStrut(5)
      .Add(std::move(sep_view_lite_edge), 0)
      .Add(std::move(sep_view_dark_edge), 0)
      .AddStrut(5)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(create_btn))
      .Add(std::move(open_btn))
      .Add(std::move(open_recent_btn))
      .Add(std::move(tools_btn))
      .Add(std::move(prefs_btn))
      .SetInsets(5, 5, 5, 5)
      .End();

  // Setup the tooltips
  create_btn_->SetToolTip(str(s_bubblehelp_new));
  open_btn_->SetToolTip(str(s_bubblehelp_open));
  open_recent_btn_->SetToolTip(str(s_bubblehelp_open_recent));
  prefs_btn_->SetToolTip(str(s_bubblehelp_prefs));
  tools_btn_->SetToolTip(str(s_bubblehelp_tools));

  // NewGUI port: the window starts at the size the layout prefers (Haiku's grew
  // from its tiny frame to the buttons' explicit minimum width, which is less
  // than "Preferences" needs)
  ResizeToPreferred();

  // Center window on-screen
  CenterOnScreen();

  // Restore from prefs
  if (prefs_windows().find_bool_def(pf_welcome_wnd, true)) {
    if (auto frame = prefs_windows().FindRect(pf_welcome_wnd_frame)) {
      MoveTo({.x = frame->x0, .y = frame->y0});
      ResizeTo(frame->Width(), frame->Height());
    }
  }

  const int8 startup_action = prefs_misc().find_int8_def(pf_startup, 0);
  if (startup_action == 0 || !startup) {
    wants_to_show_ = true;
  } else if (startup_action == 1) {
    (void)AppMessenger().SendMessage(msg_file_new);
  } else if (startup_action == 2) {
    (void)AppMessenger().SendMessage(msg_file_open);
  }
}

bool StartupWindow::wants_to_show() const { return wants_to_show_; }

bool StartupWindow::QuitRequested() {
  if (prefs_windows().find_bool_def(pf_welcome_wnd, true)) {
    (void)prefs_windows().SetRect(pf_welcome_wnd_frame, Frame());
  }

  return BWindow::QuitRequested();
}

StartupWindow::~StartupWindow() {
  (void)AppMessenger().SendMessage(msg_close_startup);
}

void StartupWindow::show_menu_below(std::unique_ptr<BPopUpMenu> menu,
                                    ImageButton* button) {
  // At the left bottom corner of the button; the menu is destroyed when it
  // closed
  const gfx::Rect frame = button->Frame();
  const gfx::Point screen_pt =
      ConvertToScreen(gfx::Point{.x = frame.x0, .y = frame.y1});
  BPopUpMenu::GoOptions options;
  options.autoInvoke = true;
  (void)BPopUpMenu::Go(std::move(menu), screen_pt, options);
}

void StartupWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case msg_file_open:
    case msg_file_new:
    case msg_edit_preferences: {
      (void)AppMessenger().SendMessage(*message);
      break;
    }

    case kSimpleData: {
      // Files dropped on the window are opened (NewGUI: their paths in "paths")
      if (message->WasDropped() && message->HasData("paths")) {
        BMessage refs(*message);
        refs.what = kRefsReceived;
        (void)AppMessenger().SendMessage(refs);
      }
      break;
    }

    case msg_file_open_recent: {
      show_menu_below(
          recent_mgr_->build_pop_up_menu(nullptr, "refs", AppMessenger()),
          open_recent_btn_);
      break;
    }

    case msg_tools_list: {
      show_menu_below(build_tools_pop_up_menu(), tools_btn_);
      break;
    }

    case msg_update_recent: {
      // this isn't needed as we can always call build_pop_up_menu() not a big
      // deal, but i have provided for the future where we may be in a situation
      // where we may not control the showing of the context menu in which case
      // we will need to update it every time a change is made, this is
      // completely useless for the time being -- but its better implemented
      // this way If this need to be implemented also see
      // Beezer::MessageReceived()'s msg_update_recent case.
      break;
    }

    default:
      BWindow::MessageReceived(message);
  }
}

}  // namespace beezer_app
