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

#include <beezer/log_text_view.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/clipboard.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cctype>
#include <cstring>
#include <span>

namespace beezer_app {

LogTextView::LogTextView(gfx::Rect frame, const char* name,
                         ResizingMode resize_mask, ViewFlags flags)
    : widgets::TextView(frame, name, internal_text_rect, resize_mask, flags) {
  init_self();
}

void LogTextView::init_self() {
  context_menu_ = nullptr;
  make_editable(false);
  set_word_wrap(false);
}

void LogTextView::set_context_menu(widgets::PopUpMenu* context_menu) {
  context_menu_ = context_menu;
}

void LogTextView::add_text(const char* text, bool new_line,
                           bool capitalize_first_letter,
                           bool trim_leading_spaces) {
  // NewGUI port: appends at the end (Haiku's version inserted before the last
  // character, which put a newline before the text of the first line too and
  // the text before the end of the last)
  if (text == nullptr) {
    return;
  }

  if (new_line && text_length() > 0) {
    insert(text_length(), "\n");
  }

  // Skip all leading spaces
  if (trim_leading_spaces) {
    while (*text == ' ') {
      text++;
    }
  }

  BString out_text = text;
  out_text.RemoveAll("\n");
  if (capitalize_first_letter && out_text.Length() > 0) {
    out_text.SetByteAt(0, (char)toupper(out_text.ByteAt(0)));
  }

  insert(text_length(), out_text.String());
  select(text_length(), text_length());
  scroll_to_selection();
}

void LogTextView::mouse_down(gfx::Point point) {
  const Message* msg = window()->current_message();
  const int32 button = msg != nullptr ? msg->get_int32("buttons", 1) : 1;

  // Detect right click for context menu popup
  if (button == 2 && context_menu_ != nullptr && text_length() > 0) {
    const Messenger target(window());
    const widgets::PopUpMenu::GoOptions options;
    (void)context_menu_->go(
        convert_to_screen(point), options,
        [target](widgets::MenuItem* selected_item) {
          if (selected_item != nullptr && selected_item->message() != nullptr) {
            (void)target.send_message(*selected_item->message());
          }
        });
  } else {  // Bug Fix -- else added, otherwise selection will take place after
            // RIGHT-click
    widgets::TextView::mouse_down(point);
  }
}

void LogTextView::copy() {
  // If no selection, copy all the content, else copy only the selected content.
  int32 sel_start = 0;
  int32 sel_end = 0;
  get_selection(&sel_start, &sel_end);
  if (sel_start == sel_end) {
    const std::string_view content = text();
    if (content.empty()) {
      return;
    }

    Clipboard& clipboard = Clipboard::system();
    if (clipboard.lock()) {
      (void)clipboard.clear();
      if (Message* clip = clipboard.data()) {
        (void)clip->add_data(
            "content/plain", TypeCode::mime,
            std::as_bytes(std::span(content.data(), content.size())));
        (void)clipboard.commit();
      }
      clipboard.unlock();
    }
  } else {
    widgets::TextView::copy(&Clipboard::system());

    // Now remove the selection (if there was any)
    select(sel_end, sel_end);
  }
}

void LogTextView::make_focus(bool focused) {
  if (window() != nullptr) {
    (void)window()->post_message(msg_got_focus);
  }
  widgets::TextView::make_focus(focused);
}

}  // namespace beezer_app
