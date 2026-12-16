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

#pragma once

#include <beezer/namespaces.hpp>

#include <String.h>
#include <libbeezer/newgui.hpp>
#include <libngui/message_runner.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <memory>
#include <string>

namespace beezer_app {

constexpr std::chrono::microseconds scroll_delay{35000};
constexpr uint32 msg_close_about = 'clab';
constexpr uint32 msg_scroll_credits = 'scrl';

// NewGUI port: the credits scroll on the window's thread, one pixel per message
// of a MessageRunner; Haiku's version had a thread of its own that locked the
// window, which NewGUI's windows do not allow. The fading at the top is a
// gradient drawn over the text (Haiku's version drew a white band into the view
// while it scrolled).

class MarqueeView : public widgets::TextView {
 public:
  MarqueeView(gfx::Rect frame, const char* name, gfx::Rect text_rect,
              ResizingMode resize_mask, ViewFlags flags = ViewFlag::will_draw);

  // Inherited hooks
  void draw(look::DrawContext& context) override;
};

class AboutWindow : public Window {
 public:
  AboutWindow(const std::string& compile_time_str);
  // Tells the application it is gone (Haiku's version did in Quit())
  ~AboutWindow() override;
  AboutWindow(const AboutWindow&) = delete;
  AboutWindow& operator=(const AboutWindow&) = delete;
  AboutWindow(AboutWindow&&) = delete;
  AboutWindow& operator=(AboutWindow&&) = delete;

  // Inherited hooks
  void dispatch_message(Message* message, Handler* handler) override;
  void message_received(Message* message) override;

  MarqueeView* credits_view() const;

 private:
  // Private members
  View* back_view_{nullptr};
  BString line_feeds_;
  MarqueeView* text_view_{nullptr};
  float end_y_{0};
  std::unique_ptr<MessageRunner> scroller_;
};

}  // namespace beezer_app
