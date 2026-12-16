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

#include <libbeezer/newgui.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>

#include <string>

namespace beezer_app {

// NewGUI port: a label with a text color of its own (Haiku's version kept the
// high color and drew through a bitmap against flicker, which NewGUI's views do
// not need); mouse downs can go to another view, as before.
class BeezerStringView : public View {
 public:
  BeezerStringView(gfx::Rect frame, const char* name, const char* label,
                   ResizingMode rmask = follow_left_top,
                   ViewFlags flags = ViewFlag::will_draw);

  // Inherited hooks
  void mouse_down(gfx::Point point) override;
  void draw(look::DrawContext& context) override;
  void get_preferred_size(float* width, float* height) override;
  void attached_to_window() override;

  // Additional hooks
  virtual void set_high_color(const gfx::Color& color);
  virtual void set_text(const char* text);
  [[nodiscard]] virtual const char* text() const;
  virtual void send_mouse_events_to(View* target_view);

 protected:
  // Data members
  View* mouse_target_view_{nullptr};
  std::string text_;
  gfx::Color foreground_;
};

}  // namespace beezer_app
