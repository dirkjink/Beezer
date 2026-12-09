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
#include <libngui/Clipboard.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cctype>
#include <cstring>
#include <span>

namespace beezer_app {

LogTextView::LogTextView(gfx::Rect frame, const char* name,
                         BResizingMode resize_mask, BViewFlags flags)
    : BTextView(frame, name, internal_text_rect, resize_mask, flags) {
  init_self();
}

void LogTextView::init_self() {
  context_menu_ = nullptr;
  MakeEditable(false);
  SetWordWrap(false);
}

void LogTextView::set_context_menu(BPopUpMenu* context_menu) {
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

  if (new_line && TextLength() > 0) {
    Insert(TextLength(), "\n");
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

  Insert(TextLength(), out_text.String());
  Select(TextLength(), TextLength());
  ScrollToSelection();
}

void LogTextView::MouseDown(gfx::Point point) {
  const BMessage* msg = Window()->CurrentMessage();
  const int32 button = msg != nullptr ? msg->GetInt32("buttons", 1) : 1;

  // Detect right click for context menu popup
  if (button == 2 && context_menu_ != nullptr && TextLength() > 0) {
    const BMessenger window(Window());
    const BPopUpMenu::GoOptions options;
    (void)context_menu_->Go(
        ConvertToScreen(point), options, [window](BMenuItem* selected_item) {
          if (selected_item != nullptr && selected_item->Message() != nullptr) {
            (void)window.SendMessage(*selected_item->Message());
          }
        });
  } else {  // Bug Fix -- else added, otherwise selection will take place after
            // RIGHT-click
    BTextView::MouseDown(point);
  }
}

void LogTextView::Copy() {
  // If no selection, copy all the text, else copy only the selected text.
  int32 sel_start = 0;
  int32 sel_end = 0;
  GetSelection(&sel_start, &sel_end);
  if (sel_start == sel_end) {
    const std::string_view text = Text();
    if (text.empty()) {
      return;
    }

    BClipboard& clipboard = BClipboard::System();
    if (clipboard.Lock()) {
      (void)clipboard.Clear();
      if (BMessage* clip = clipboard.Data()) {
        (void)clip->AddData("text/plain", BTypeCode::Mime,
                            std::as_bytes(std::span(text.data(), text.size())));
        (void)clipboard.Commit();
      }
      clipboard.Unlock();
    }
  } else {
    BTextView::Copy(&BClipboard::System());

    // Now remove the selection (if there was any)
    Select(sel_end, sel_end);
  }
}

void LogTextView::MakeFocus(bool focused) {
  if (Window() != nullptr) {
    (void)Window()->PostMessage(msg_got_focus);
  }
  BTextView::MakeFocus(focused);
}

}  // namespace beezer_app
