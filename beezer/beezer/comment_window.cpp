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
#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

CommentWindow::CommentWindow(const Messenger& caller_window,
                             const char* archive_name, const char* comment_text,
                             const text::Font* display_font)
    : Window(gfx::Rect{0, 0, 591, 291}, str(s_comment_window_title),
             WindowLook::floating,
             caller_window.is_valid() ? WindowFeel::modal_subset
                                      : WindowFeel::normal,
             WindowFlag::auto_update_size_limits),
      caller_window_(caller_window) {
  if (caller_window_.is_valid()) {
    (void)add_to_subset(caller_window_);
  }

  // Get comment icon, construct comment holding view etc.
  const SharedBitmap comment_bmp =
      BitmapPool::load_app_vector("Img:Comment", 32, 32);
  auto comment_bmp_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{0, 0, 32, 32}, "CommentWindow:commentBmpView", comment_bmp);

  // Add the file name string view (align it vertically with the icon view)
  auto file_name_str = std::make_unique<widgets::Label>(
      "CommentWindow:FileNameView", archive_name);
  file_name_str->set_font(text::Font::bold());

  auto text_view = std::make_unique<widgets::TextView>(
      "CommentWindow:TextView", display_font, nullptr, ViewFlag::will_draw);
  text_view_ = text_view.get();
  text_view_->set_word_wrap(false);
  text_view_->set_text(comment_text != nullptr ? comment_text : "");
  for (const char key :
       {keys::insert, keys::escape, keys::del, keys::tab, keys::function_key,
        keys::page_up, keys::page_down, keys::home, keys::end}) {
    text_view_->disallow_char(static_cast<unsigned char>(key));
  }
  text_view_->set_max_bytes(32768L);
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "CommentWindow:ScrollView", std::move(text_view), ViewFlag::will_draw,
      true, true, BorderStyle::plain);

  auto save_button = std::make_unique<widgets::Button>(
      "CommentWindow:SaveButton", str(s_comment_window_save),
      std::make_unique<Message>(msg_save_comment));
  auto close_button = std::make_unique<widgets::Button>(
      "CommentWindow:CloseButton", str(s_comment_window_close),
      std::make_unique<Message>(msg_quit_requested));

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .add_group(layout::Orientation::horizontal)
      .add_strut(30)
      .add(std::move(comment_bmp_view), 0.0F)
      .add(std::move(file_name_str), 1.0F)
      .add_glue()
      .set_insets(ui_margin, ui_margin, ui_margin, ui_margin)
      .end()
      .add(std::move(scroll_view))
      .add_group(layout::Orientation::horizontal)
      .add_glue()
      .add(std::move(close_button), 0.0F)
      .add(std::move(save_button), 0.0F)
      .set_insets(ui_margin, ui_margin, ui_margin, ui_margin)
      .end();

  // Center our window on screen
  center_on_screen();
  text_view_->make_focus(true);

  // Load from prefs the window dimensions
  if (prefs_windows().find_bool_def(pf_comment_wnd, true)) {
    if (auto frame = prefs_windows().find_rect(pf_comment_wnd_frame)) {
      move_to({frame->x0, frame->y0});
      resize_to(frame->width(), frame->height());
    }
  }
}

bool CommentWindow::quit_requested() {
  if (prefs_windows().find_bool_def(pf_comment_wnd, true)) {
    (void)prefs_windows().set_rect(pf_comment_wnd_frame, frame());
  }

  return Window::quit_requested();
}

void CommentWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_save_comment: {
      // Let the main window handle talking with the archiver to write the
      // comments We will just pass it the comment (if any) as a field in a
      // Message
      Message save_message(msg_save_comment);
      const std::string_view comment_str = text_view_->text();
      if (!comment_str.empty()) {
        (void)save_message.add_string(comment_content_field, comment_str);
      }
      (void)caller_window_.send_message(save_message);
      (void)post_message(msg_quit_requested);
      break;
    }

    default:
      Window::message_received(message);
      break;
  }
}

}  // namespace beezer_app
