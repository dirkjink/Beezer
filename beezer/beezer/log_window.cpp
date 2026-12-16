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

#include <beezer/log_window.hpp>

#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

LogWindow::LogWindow(const Messenger& caller_window, const char* title,
                     const char* log_text, const text::Font* display_font)
    : Window(gfx::Rect{80, 140, 606, 356}, title, WindowLook::floating,
             caller_window.is_valid() ? WindowFeel::modal_subset
                                      : WindowFeel::modal_app,
             WindowFlag::auto_update_size_limits) {
  if (caller_window.is_valid()) {
    (void)add_to_subset(caller_window);
  }

  auto text_view = std::make_unique<widgets::TextView>(
      "LogWindow:TextView", display_font, nullptr,
      ViewFlag::will_draw | ViewFlag::frame_events);
  widgets::TextView* text = text_view.get();
  text->set_text(log_text != nullptr ? log_text : "");
  text->set_word_wrap(false);
  text->make_editable(false);
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "LogWindow:ScrollView", std::move(text_view), ViewFlag::will_draw, true,
      true, BorderStyle::plain);
  layout::builder::Group<>(this, layout::Orientation::vertical)
      .add(std::move(scroll_view));

  add_shortcut('w', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  // Center window on-screen
  center_on_screen();

  // Load from prefs if it allows
  if (prefs_windows().find_bool_def(pf_log_wnd, true)) {
    if (auto frame = prefs_windows().find_rect(pf_log_wnd_frame)) {
      move_to({frame->x0, frame->y0});
      resize_to(frame->width(), frame->height());
    }
  }
}

bool LogWindow::quit_requested() {
  if (prefs_windows().find_bool_def(pf_log_wnd, true)) {
    (void)prefs_windows().set_rect(pf_log_wnd_frame, frame());
  }

  return Window::quit_requested();
}

}  // namespace beezer_app
