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

#include <beezer/beezer_string_view.hpp>

#include <beezer/ui_constants.hpp>

#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>

#include <cmath>

namespace beezer_app {

BeezerStringView::BeezerStringView(gfx::Rect frame, const char* name,
                                   const char* label, ResizingMode rmask,
                                   ViewFlags flags)
    : View(frame, name, rmask, flags | ViewFlag::will_draw),

      text_(label != nullptr ? label : ""),
      foreground_(black_color) {}

void BeezerStringView::draw(look::DrawContext& context) {
  // The baseline three pixels above the bottom, three right of the left edge
  const gfx::Rect view_bounds = bounds();
  look().draw_label(context, text_, view_color().value_or(background_color), {},
                    gfx::Point{3, view_bounds.y1 - 1 - 3}, &foreground_);
}

void BeezerStringView::set_text(const char* text) {
  text_ = text != nullptr ? text : "";
  invalidate();
}

const char* BeezerStringView::text() const { return text_.c_str(); }

void BeezerStringView::attached_to_window() {
  // The background of the parent
  if (parent() != nullptr) {
    set_view_color(parent()->view_color());
  }

  View::attached_to_window();
}

void BeezerStringView::set_high_color(const gfx::Color& color) {
  foreground_ = color;
  invalidate();
}

void BeezerStringView::get_preferred_size(float* width, float* height) {
  text::FontHeight fnt_ht{};
  get_font_height(&fnt_ht);
  *height = std::ceil(6 + fnt_ht.ascent + fnt_ht.descent) + 1;
  *width = std::ceil(6 + string_width(text_)) + 1;
}

void BeezerStringView::send_mouse_events_to(View* view) {
  mouse_target_view_ = view;
}

void BeezerStringView::mouse_down(gfx::Point point) {
  if (mouse_target_view_ != nullptr) {
    mouse_target_view_->mouse_down(point);
  }

  View::mouse_down(point);
}

}  // namespace beezer_app
