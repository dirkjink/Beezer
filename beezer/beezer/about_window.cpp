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
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Bitmap.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/Handler.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageRunner.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/LinearGradient.hpp>
#include <libngui/gfx/Paint.hpp>
#include <libngui/gfx/Rect.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

MarqueeView::MarqueeView(gfx::Rect frame, const char* name, gfx::Rect text_rect,
                         BResizingMode resize_mask, BViewFlags flags)
    : BTextView(frame, name, text_rect, resize_mask, flags) {}

void MarqueeView::Draw(DrawContext& context) {
  BTextView::Draw(context);

  // The text fades in at the top: from the background color to transparent
  const gfx::Rect bounds = Bounds();
  const gfx::Color background = ViewColor().value_or(white_color);
  gfx::Color clear = background;
  clear.a = 0;
  const auto stops =
      std::to_array<gfx::GradientStop>({{.offset = 0.0F, .color = background},
                                        {.offset = 1.0F, .color = clear}});
  auto gradient =
      gfx::LinearGradient::Create({.x = bounds.x0, .y = bounds.y0},
                                  {.x = bounds.x0, .y = bounds.y0 + 12}, stops);
  if (!gradient) {
    return;
  }
  gfx::Paint fade;
  fade.gradient = *gradient;
  context.canvas.FillRect(
      {.x0 = bounds.x0, .y0 = bounds.y0, .x1 = bounds.x1, .y1 = bounds.y0 + 12},
      fade);
}

AboutWindow::AboutWindow(const std::string& compile_time_str)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 320, .y1 = 375},
              str(s_about_title), BWindowLook::Modal, BWindowFeel::ModalApp,
              // NewGUI has no B_NOT_MINIMIZABLE (a modal window has no minimize
              // button anyway)
              BWindowFlag::NotZoomable | BWindowFlag::NotResizable) {
  const gfx::Rect bounds(Bounds());
  auto back_view = std::make_unique<BView>(bounds, "AboutWindow:BackView",
                                           kFollowAll, BViewFlag::WillDraw);
  back_view_ = back_view.get();
  AddChild(std::move(back_view));

  // NewGUI port: the picture is a file (data/images, Haiku's version had it as
  // a resource); without it the credits scroll on the panel's color (Haiku's
  // version told the user and closed)
  if (const std::shared_ptr<BBitmap> title_bmp =
          load_png(image_directory() / "AboutBox.png")) {
    back_view_->SetViewColor(white_color);
    back_view_->SetViewBitmap(*title_bmp);
  } else {
    back_view_->SetViewUIColor(BColorWhich::PanelBackground);
  }

  auto text_view = std::make_unique<MarqueeView>(
      gfx::Rect{
          .x0 = 15, .y0 = 130, .x1 = bounds.x1 - 15, .y1 = bounds.y1 - 45},
      "AboutWindow:CreditsView",
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = bounds.x1 - (2 * 15) - 5, .y1 = 0},
      kFollowLeftTop);
  text_view_ = text_view.get();
  back_view_->AddChild(std::move(text_view));

  text_view_->SetStylable(true);
  text_view_->MakeSelectable(false);
  text_view_->MakeEditable(false);
  text_view_->SetAlignment(BHorizontalAlignment::Center);
  text_view_->SetViewColor(back_view_->ViewColor().value_or(white_color));
  const BFont plain = BFont::Plain();
  text_view_->SetFontAndColor(&plain, kFontAll, &black_color);

  // Calculate no of '\n's to leave to make the text go to the bottom, calculate
  // the no. of lines
  FontHeight fnt_ht{};
  text_view_->GetFontHeight(&fnt_ht);
  const int32 no_of_lines =
      (int32)(text_view_->Frame().Height() /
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

  text_view_->SetText(line_feeds_.String());
  text_view_->Insert(line_feeds_.Length(), format_str.String());

  const auto sub_headings = std::to_array<const char*>(
      {str(s_about_programming), str(s_about_column_list_view),
       str(s_about_splitpane), str(s_about_urlview), str(s_about_beshare),
       str(s_about_7_zip), str(s_about_doc_updates), str(s_about_disclaimer)});
  const auto main_headings = std::to_array<const char*>(
      {str(s_about_credits), str(s_about_legal_mumbo_jumbo),
       str(s_about_special_thanks)});

  // Search and color sub headings, then main headings
  const BString temp(text_view_->Text().data(),
                     static_cast<int32>(text_view_->Text().size()));
  for (const char* heading : sub_headings) {
    if (const int32 strt = temp.FindFirst(heading); strt != B_ERROR) {
      text_view_->SetFontAndColor(strt, strt + (int32)strlen(heading), &plain,
                                  kFontAll, &about_sub_heading);
    }
  }
  for (const char* heading : main_headings) {
    if (const int32 strt = temp.FindFirst(heading); strt != B_ERROR) {
      text_view_->SetFontAndColor(strt, strt + (int32)strlen(heading), &plain,
                                  kFontAll, &about_main_heading);
    }
  }

  // The credits start again when their end has scrolled past the window's
  // bottom
  end_y_ =
      text_view_->PointAt(text_view_->TextLength() - 1).y + bounds.Height();

  // Center window on-screen
  CenterOnScreen();

  scroller_ = std::make_unique<BMessageRunner>(
      BMessenger(this), BMessage(M_SCROLL_CREDITS),
      std::chrono::microseconds(K_SCROLL_DELAY));
}

AboutWindow::~AboutWindow() {
  scroller_.reset();
  (void)AppMessenger().SendMessage(M_CLOSE_ABOUT);
}

MarqueeView* AboutWindow::credits_view() const { return text_view_; }

void AboutWindow::MessageReceived(BMessage* message) {
  if (message->what == msg_switch_window) {
    // NewGUI port: the application asks it to come to the front
    Activate(true);
    return;
  }

  if (message->what != M_SCROLL_CREDITS) {
    BWindow::MessageReceived(message);
    return;
  }

  // Control the scrolling view
  text_view_->ScrollBy(0, 1);
  if (text_view_->Bounds().y1 > end_y_) {
    text_view_->ScrollTo({.x = 0, .y = 0});
  }
}

void AboutWindow::DispatchMessage(BMessage* message, BHandler* handler) {
  switch (message->what) {
    case kKeyDown:
    case kMouseDown: {
      // A click or a key closes the window; Quit() ends the loop after this
      // message
      Quit();
      return;
    }
    default:
      break;
  }

  BWindow::DispatchMessage(message, handler);
}

}  // namespace beezer_app
