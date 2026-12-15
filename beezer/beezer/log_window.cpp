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

#include <libngui/AppDefs.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

LogWindow::LogWindow(const BMessenger& caller_window, const char* title,
                     const char* log_text, const BFont* display_font)
    : BWindow(gfx::Rect{.x0 = 80, .y0 = 140, .x1 = 606, .y1 = 356}, title,
              BWindowLook::Floating,
              caller_window.IsValid() ? BWindowFeel::ModalSubset
                                      : BWindowFeel::ModalApp,
              BWindowFlag::AutoUpdateSizeLimits) {
  if (caller_window.IsValid()) {
    (void)AddToSubset(caller_window);
  }

  auto text_view =
      std::make_unique<BTextView>("LogWindow:TextView", display_font, nullptr,
                                  BViewFlag::WillDraw | BViewFlag::FrameEvents);
  BTextView* text = text_view.get();
  text->SetText(log_text != nullptr ? log_text : "");
  text->SetWordWrap(false);
  text->MakeEditable(false);
  auto scroll_view = std::make_unique<BScrollView>(
      "LogWindow:ScrollView", std::move(text_view), BViewFlag::WillDraw, true,
      true, BBorderStyle::Plain);
  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .Add(std::move(scroll_view));

  AddShortcut('w', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  // Center window on-screen
  CenterOnScreen();

  // Load from prefs if it allows
  if (prefs_windows().find_bool_def(pf_log_wnd, true)) {
    if (auto frame = prefs_windows().FindRect(pf_log_wnd_frame)) {
      MoveTo({.x = frame->x0, .y = frame->y0});
      ResizeTo(frame->Width(), frame->Height());
    }
  }
}

bool LogWindow::QuitRequested() {
  if (prefs_windows().find_bool_def(pf_log_wnd, true)) {
    (void)prefs_windows().SetRect(pf_log_wnd_frame, Frame());
  }

  return BWindow::QuitRequested();
}

}  // namespace beezer_app
