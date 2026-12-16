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

#include <beezer/about_window.hpp>

#include <beezer/image_loader.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/ui_constants.hpp>

#include <Errors.h>
#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/bitmap.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/linear_gradient.hpp>
#include <libngui/gfx/paint.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/handler.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/message_runner.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

MarqueeView::MarqueeView(gfx::Rect frame, const char* name, gfx::Rect text_rect,
                         ResizingMode resize_mask, ViewFlags flags)
    : widgets::TextView(frame, name, text_rect, resize_mask, flags) {}

void MarqueeView::draw(look::DrawContext& context) {
  widgets::TextView::draw(context);

  // The text fades in at the top: from the background color to transparent
  const gfx::Rect view_bounds = bounds();
  const gfx::Color background = view_color().value_or(white_color);
  gfx::Color clear = background;
  clear.a = 0;
  const auto stops =
      std::to_array<gfx::GradientStop>({{.offset = 0.0F, .color = background},
                                        {.offset = 1.0F, .color = clear}});
  auto gradient =
      gfx::LinearGradient::create({view_bounds.x0, view_bounds.y0},
                                  {view_bounds.x0, view_bounds.y0 + 12}, stops);
  if (!gradient) {
    return;
  }
  gfx::Paint fade;
  fade.gradient = *gradient;
  context.canvas.fill_rect(
      {view_bounds.x0, view_bounds.y0, view_bounds.x1, view_bounds.y0 + 12},
      fade);
}

AboutWindow::AboutWindow(const std::string& compile_time_str)
    : Window(gfx::Rect{0, 0, 320, 375}, str(s_about_title), WindowLook::modal,
             WindowFeel::modal_app,
             // NewGUI has no B_NOT_MINIMIZABLE (a modal window has no minimize
             // button anyway)
             WindowFlag::not_zoomable | WindowFlag::not_resizable) {
  const gfx::Rect window_bounds = bounds();
  auto back_view = std::make_unique<View>(window_bounds, "AboutWindow:BackView",
                                          follow_all, ViewFlag::will_draw);
  back_view_ = back_view.get();
  add_child(std::move(back_view));

  // NewGUI port: the picture is a file (data/images, Haiku's version had it as
  // a resource); without it the credits scroll on the panel's color (Haiku's
  // version told the user and closed)
  if (const std::shared_ptr<gfx::Bitmap> title_bmp =
          load_png(image_directory() / "AboutBox.png")) {
    back_view_->set_view_color(white_color);
    back_view_->set_view_bitmap(*title_bmp);
  } else {
    back_view_->set_view_color(look::ColorRole::panel_background);
  }

  auto text_view = std::make_unique<MarqueeView>(
      gfx::Rect{15, 130, window_bounds.x1 - 15, window_bounds.y1 - 45},
      "AboutWindow:CreditsView",
      gfx::Rect{0, 0, window_bounds.x1 - (2 * 15) - 5, 0}, follow_left_top);
  text_view_ = text_view.get();
  back_view_->add_child(std::move(text_view));

  text_view_->set_stylable(true);
  text_view_->make_selectable(false);
  text_view_->make_editable(false);
  text_view_->set_alignment(layout::HorizontalAlignment::center);
  text_view_->set_view_color(back_view_->view_color().value_or(white_color));
  const text::Font plain = text::Font::plain();
  text_view_->set_font_and_color(&plain, text::font_all, &black_color);

  // Calculate no of '\n's to leave to make the text go to the bottom, calculate
  // the no. of lines
  text::FontHeight fnt_ht{};
  text_view_->get_font_height(&fnt_ht);
  const int32 no_of_lines =
      (int32)(text_view_->frame().height() /
              (fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading));
  for (int32 i = 0; i < no_of_lines; i++) {
    line_feeds_ << "\n";
  }

  BString format_str = str(s_about_string);
#ifdef DEBUG
  formatStr.ReplaceAll("$DEBUG_BUILD$", str(S_DEBUG_RELEASE));
#else
  format_str.ReplaceAll("$DEBUG_BUILD$", str(s_public_release));
#endif
  format_str.ReplaceAll("$BUILD_DATE$", compile_time_str.c_str());
  format_str.ReplaceAll("$S_PROGRAMMING$", str(s_about_programming));
  format_str.ReplaceAll("$S_CREDITS$", str(s_about_credits));
  format_str.ReplaceAll("$S_COLUMN_LIST_VIEW$", str(s_about_column_list_view));
  format_str.ReplaceAll("$S_SPLITPANE$", str(s_about_splitpane));
  format_str.ReplaceAll("$S_URLVIEW$", str(s_about_urlview));
  format_str.ReplaceAll("$S_BESHARE$", str(s_about_beshare));
  format_str.ReplaceAll("$S_7ZIP$", str(s_about_7_zip));
  format_str.ReplaceAll("$S_DOC_UPDATES$", str(s_about_doc_updates));
  format_str.ReplaceAll("$S_LEGAL_MUMBO_JUMBO$",
                        str(s_about_legal_mumbo_jumbo));
  format_str.ReplaceAll("$S_DISCLAIMER$", str(s_about_disclaimer));
  format_str.ReplaceAll("$S_SPECIAL_THANKS$", str(s_about_special_thanks));

  text_view_->set_text(line_feeds_.String());
  text_view_->insert(line_feeds_.Length(), format_str.String());

  const auto sub_headings = std::to_array<const char*>(
      {str(s_about_programming), str(s_about_column_list_view),
       str(s_about_splitpane), str(s_about_urlview), str(s_about_beshare),
       str(s_about_7_zip), str(s_about_doc_updates), str(s_about_disclaimer)});
  const auto main_headings = std::to_array<const char*>(
      {str(s_about_credits), str(s_about_legal_mumbo_jumbo),
       str(s_about_special_thanks)});

  // Search and color sub headings, then main headings
  const BString temp(text_view_->text().data(),
                     static_cast<int32>(text_view_->text().size()));
  for (const char* heading : sub_headings) {
    if (const int32 strt = temp.FindFirst(heading); strt != B_ERROR) {
      text_view_->set_font_and_color(strt, strt + (int32)strlen(heading),
                                     &plain, text::font_all,
                                     &about_sub_heading);
    }
  }
  for (const char* heading : main_headings) {
    if (const int32 strt = temp.FindFirst(heading); strt != B_ERROR) {
      text_view_->set_font_and_color(strt, strt + (int32)strlen(heading),
                                     &plain, text::font_all,
                                     &about_main_heading);
    }
  }

  // The credits start again when their end has scrolled past the window's
  // bottom
  end_y_ = text_view_->point_at(text_view_->text_length() - 1).y +
           window_bounds.height();

  // Center window on-screen
  center_on_screen();

  scroller_ = std::make_unique<MessageRunner>(
      Messenger(this), Message(msg_scroll_credits), scroll_delay);
}

AboutWindow::~AboutWindow() {
  scroller_.reset();
  (void)app_messenger().send_message(msg_close_about);
}

MarqueeView* AboutWindow::credits_view() const { return text_view_; }

void AboutWindow::message_received(Message* message) {
  if (message->what == msg_switch_window) {
    // NewGUI port: the application asks it to come to the front
    activate(true);
    return;
  }

  if (message->what != msg_scroll_credits) {
    Window::message_received(message);
    return;
  }

  // Control the scrolling view
  text_view_->scroll_by(0, 1);
  if (text_view_->bounds().y1 > end_y_) {
    text_view_->scroll_to({0, 0});
  }
}

void AboutWindow::dispatch_message(Message* message, Handler* handler) {
  switch (message->what) {
    case msg_key_down:
    case msg_mouse_down: {
      // A click or a key closes the window; Quit() ends the loop after this
      // message
      quit();
      return;
    }
    default:
      break;
  }

  Window::dispatch_message(message, handler);
}

}  // namespace beezer_app
