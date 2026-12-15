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

#include <beezer/comment_window.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <libbeezer/msg_constants.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

CommentWindow::CommentWindow(const BMessenger& caller_window,
                             const char* archive_name, const char* comment_text,
                             const BFont* display_font)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 591, .y1 = 291},
              str(s_comment_window_title), BWindowLook::Floating,
              caller_window.IsValid() ? BWindowFeel::ModalSubset
                                      : BWindowFeel::Normal,
              BWindowFlag::AutoUpdateSizeLimits),
      caller_window_(caller_window) {
  if (caller_window_.IsValid()) {
    (void)AddToSubset(caller_window_);
  }

  // Get comment icon, construct comment holding view etc.
  const SharedBitmap comment_bmp =
      BitmapPool::load_app_vector("Img:Comment", 32, 32);
  auto comment_bmp_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 32, .y1 = 32},
      "CommentWindow:commentBmpView", comment_bmp);

  // Add the file name string view (align it vertically with the icon view)
  auto file_name_str =
      std::make_unique<BStringView>("CommentWindow:FileNameView", archive_name);
  file_name_str->SetFont(BFont::Bold());

  auto text_view = std::make_unique<BTextView>(
      "CommentWindow:TextView", display_font, nullptr, BViewFlag::WillDraw);
  text_view_ = text_view.get();
  text_view_->SetWordWrap(false);
  text_view_->SetText(comment_text != nullptr ? comment_text : "");
  for (const char key : {keys::kInsert, keys::kEscape, keys::kDelete,
                         keys::kTab, keys::kFunctionKey, keys::kPageUp,
                         keys::kPageDown, keys::kHome, keys::kEnd}) {
    text_view_->DisallowChar(static_cast<unsigned char>(key));
  }
  text_view_->SetMaxBytes(32768L);
  auto scroll_view = std::make_unique<BScrollView>(
      "CommentWindow:ScrollView", std::move(text_view), BViewFlag::WillDraw,
      true, true, BBorderStyle::Plain);

  auto save_button = std::make_unique<BButton>(
      "CommentWindow:SaveButton", str(s_comment_window_save),
      std::make_unique<BMessage>(msg_save_comment));
  auto close_button = std::make_unique<BButton>(
      "CommentWindow:CloseButton", str(s_comment_window_close),
      std::make_unique<BMessage>(kQuitRequested));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .AddGroup(BOrientation::Horizontal)
      .AddStrut(30)
      .Add(std::move(comment_bmp_view), 0.0F)
      .Add(std::move(file_name_str), 1.0F)
      .AddGlue()
      .SetInsets(ui_margin, ui_margin, ui_margin, ui_margin)
      .End()
      .Add(std::move(scroll_view))
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .Add(std::move(close_button), 0.0F)
      .Add(std::move(save_button), 0.0F)
      .SetInsets(ui_margin, ui_margin, ui_margin, ui_margin)
      .End();

  // Center our window on screen
  CenterOnScreen();
  text_view_->MakeFocus(true);

  // Load from prefs the window dimensions
  if (prefs_windows().find_bool_def(pf_comment_wnd, true)) {
    if (auto frame = prefs_windows().FindRect(pf_comment_wnd_frame)) {
      MoveTo({.x = frame->x0, .y = frame->y0});
      ResizeTo(frame->Width(), frame->Height());
    }
  }
}

bool CommentWindow::QuitRequested() {
  if (prefs_windows().find_bool_def(pf_comment_wnd, true)) {
    (void)prefs_windows().SetRect(pf_comment_wnd_frame, Frame());
  }

  return BWindow::QuitRequested();
}

void CommentWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case msg_save_comment: {
      // Let the main window handle talking with the archiver to write the
      // comments We will just pass it the comment (if any) as a field in a
      // BMessage
      BMessage save_message(msg_save_comment);
      const std::string_view comment_str = text_view_->Text();
      if (!comment_str.empty()) {
        (void)save_message.AddString(comment_content_field, comment_str);
      }
      (void)caller_window_.SendMessage(save_message);
      (void)PostMessage(kQuitRequested);
      break;
    }

    default:
      BWindow::MessageReceived(message);
      break;
  }
}

}  // namespace beezer_app
