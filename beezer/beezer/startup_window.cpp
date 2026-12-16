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
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/window.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

HeadingView::HeadingView(const char* name, const char* text,
                         const gfx::Color& color)
    : View(name, ViewFlag::will_draw), text_(text), color_(color) {
  set_font(text::Font::bold());
  set_view_color(look::ColorRole::panel_background);
}

void HeadingView::draw(look::DrawContext& context) {
  text::FontHeight height{};
  get_font_height(&height);
  const float y = std::floor(
      ((bounds().height() - (height.ascent + height.descent)) / 2.0F) +
      height.ascent);
  look().draw_label(
      context, text_,
      look::Palette::current().get(look::ColorRole::panel_background), {},
      gfx::Point{0, y}, &color_);
}

void HeadingView::get_preferred_size(float* width, float* height) {
  text::FontHeight font_height{};
  get_font_height(&font_height);
  *width = std::ceil(string_width(text_));
  *height =
      std::ceil(font_height.ascent + font_height.descent + font_height.leading);
}

const std::string& HeadingView::text() const { return text_; }

namespace {

// A line one pixel high in \a color, across the window
std::unique_ptr<View> separator_line(const char* name,
                                     const gfx::Color& color) {
  auto view = std::make_unique<View>(name, ViewFlag::will_draw);
  view->set_view_color(color);
  view->set_explicit_min_size({0, 1});
  view->set_explicit_max_size({layout::size_unlimited, 1});
  return view;
}

}  // namespace

StartupWindow::StartupWindow(RecentMgr* recent_mgr, bool startup)
    : Window(gfx::Rect{10, 10, 11, 101}, app_title, WindowLook::titled,
             WindowFlag::not_resizable | WindowFlag::not_zoomable |
                 WindowFlag::auto_update_size_limits),
      recent_mgr_(recent_mgr) {
  auto heading = std::make_unique<HeadingView>(
      "StartupWindow:HeadingView", str(s_welcome_to), startup_main_heading);
  heading_view_ = heading.get();

  const gfx::Color background =
      look::Palette::current().get(look::ColorRole::panel_background);
  auto sep_view_lite_edge =
      separator_line("StartupWindow:SepViewLiteEdge",
                     look::tint_color(background, look::darken2_tint));
  auto sep_view_dark_edge =
      separator_line("StartupWindow:SepViewDarkEdge", white_color);

  BitmapPool* bmps = BitmapPool::current();
  auto button = [&](const char* name, int text, SharedBitmap icon,
                    uint32 command) {
    auto created = std::make_unique<ImageButton>(
        name, str(text), std::move(icon), nullptr,
        std::make_unique<Message>(command), false, background, below_icon,
        false, true, true);
    // NewGUI port: at least the toolbar's width, more if the label needs it
    float width = 0.0F;
    float height = 0.0F;
    created->get_preferred_size(&width, &height);
    created->set_explicit_min_size(
        {std::fmax(toolbar_width, width), layout::size_unset});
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

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .add_strut(5)
      .add_group(layout::Orientation::horizontal)
      .add_glue()
      .add(std::move(heading))
      .add_glue()
      .end()
      .add_strut(5)
      .add(std::move(sep_view_lite_edge), 0)
      .add(std::move(sep_view_dark_edge), 0)
      .add_strut(5)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(create_btn))
      .add(std::move(open_btn))
      .add(std::move(open_recent_btn))
      .add(std::move(tools_btn))
      .add(std::move(prefs_btn))
      .set_insets(5, 5, 5, 5)
      .end();

  // Setup the tooltips
  create_btn_->set_tool_tip(str(s_bubblehelp_new));
  open_btn_->set_tool_tip(str(s_bubblehelp_open));
  open_recent_btn_->set_tool_tip(str(s_bubblehelp_open_recent));
  prefs_btn_->set_tool_tip(str(s_bubblehelp_prefs));
  tools_btn_->set_tool_tip(str(s_bubblehelp_tools));

  // NewGUI port: the window starts at the size the layout prefers (Haiku's grew
  // from its tiny frame to the buttons' explicit minimum width, which is less
  // than "Preferences" needs)
  resize_to_preferred();

  // Center window on-screen
  center_on_screen();

  // Restore from prefs
  if (prefs_windows().find_bool_def(pf_welcome_wnd, true)) {
    if (auto frame = prefs_windows().find_rect(pf_welcome_wnd_frame)) {
      move_to({frame->x0, frame->y0});
      resize_to(frame->width(), frame->height());
    }
  }

  const int8 startup_action = prefs_misc().find_int8_def(pf_startup, 0);
  if (startup_action == 0 || !startup) {
    wants_to_show_ = true;
  } else if (startup_action == 1) {
    (void)app_messenger().send_message(msg_file_new);
  } else if (startup_action == 2) {
    (void)app_messenger().send_message(msg_file_open);
  }
}

bool StartupWindow::wants_to_show() const { return wants_to_show_; }

bool StartupWindow::quit_requested() {
  if (prefs_windows().find_bool_def(pf_welcome_wnd, true)) {
    (void)prefs_windows().set_rect(pf_welcome_wnd_frame, frame());
  }

  return Window::quit_requested();
}

StartupWindow::~StartupWindow() {
  (void)app_messenger().send_message(msg_close_startup);
}

void StartupWindow::show_menu_below(std::unique_ptr<widgets::PopUpMenu> menu,
                                    ImageButton* button) {
  // At the left bottom corner of the button; the menu is destroyed when it
  // closed
  const gfx::Rect frame = button->frame();
  const gfx::Point screen_pt =
      convert_to_screen(gfx::Point{frame.x0, frame.y1});
  widgets::PopUpMenu::GoOptions options;
  options.auto_invoke = true;
  (void)widgets::PopUpMenu::go(std::move(menu), screen_pt, options);
}

void StartupWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_file_open:
    case msg_file_new:
    case msg_edit_preferences: {
      (void)app_messenger().send_message(*message);
      break;
    }

    case msg_simple_data: {
      // Files dropped on the window are opened (NewGUI: their paths in "paths")
      if (message->was_dropped() && message->has_data("paths")) {
        Message refs(*message);
        refs.what = msg_refs_received;
        (void)app_messenger().send_message(refs);
      }
      break;
    }

    case msg_file_open_recent: {
      show_menu_below(
          recent_mgr_->build_pop_up_menu(nullptr, "refs", app_messenger()),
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
      // Beezer::message_received()'s msg_update_recent case.
      break;
    }

    default:
      Window::message_received(message);
  }
}

}  // namespace beezer_app
