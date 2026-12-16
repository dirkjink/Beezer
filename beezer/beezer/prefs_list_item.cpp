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

#include <beezer/prefs_list_item.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/draw_utils.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/ui_constants.hpp>

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/paint.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/string_item.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace beezer_app {

PrefsListItem::PrefsListItem(const char* text, SharedBitmap bmp, bool make_bold)
    : widgets::StringItem(text),
      make_bold_(make_bold),
      bitmap_(std::move(bmp)) {
  sel_text_color_ =
      prefs_interface().find_color_def(pf_act_fore, active_fore_color);
  sel_back_color_ =
      prefs_interface().find_color_def(pf_act_back, active_select_color);
}

void PrefsListItem::update(View* owner, const text::TextSystem& text,
                           const text::Font* font) {
  // Room for the icon, else a little more than a line (Haiku's version set the
  // heights)
  widgets::StringItem::update(owner, text, font);
  if (bitmap_) {
    set_height(std::max(bitmap_->bounds().height() + 8, height() + 8));
  } else {
    set_height(height() + 6);
  }
}

void PrefsListItem::draw_item(View* owner, look::DrawContext& context,
                              gfx::Rect frame, const gfx::Color& /*textColor*/,
                              bool complete) {
  gfx::Canvas& canvas = context.canvas;
  const gfx::Color background = owner->view_color().value_or(background_color);
  if (is_selected() || complete) {
    const gfx::Color color = is_selected() ? sel_back_color_ : background;
    canvas.fill_rect(frame, gfx::Paint{.color = color});

    // lighten top 2 lines, darken bottom 2 lines (cool effect!!)
    const float right = frame.x1 - 1;
    draw_pixel_line(canvas, frame.x0, frame.y0, right, frame.y0,
                    look::tint_color(color, look::lighten2_tint));
    draw_pixel_line(canvas, frame.x0, frame.y0 + 1, right, frame.y0 + 1,
                    look::tint_color(color, look::lighten1_tint));
    const gfx::Color special_dark1 =
        offset_color(look::tint_color(color, look::darken1_tint), 10);
    draw_pixel_line(canvas, frame.x0, frame.y1 - 2, right, frame.y1 - 2,
                    special_dark1);
    draw_pixel_line(canvas, frame.x0, frame.y1 - 1, right, frame.y1 - 1,
                    offset_color(special_dark1, -20));
  }

  gfx::Color text_color = black_color;
  if (!is_enabled()) {
    text_color = gfx::Color::from_rgba8(182, 182, 182, 255);
  } else if (is_selected()) {
    text_color = sel_text_color_;
  }

  float text_left = frame.x0 + 6;
  if (bitmap_) {
    // Draw bitmap at the left, the string right of it
    const gfx::Rect pixels = bitmap_->bounds();
    const float y =
        std::round(frame.y0 + ((frame.height() - pixels.height()) / 2));
    canvas.draw_image(
        bitmap_->image(), {0, 0, pixels.width(), pixels.height()},
        {frame.x0 + 6, y, frame.x0 + 6 + pixels.width(), y + pixels.height()});
    text_left += pixels.width() + 6;
  }

  // The selected item in the bold font, if it was asked for (makeBold), as in
  // Haiku's version
  const text::Font bold = text::Font::bold();
  look::DrawContext text_context = context;
  if (make_bold_ && is_selected()) {
    text_context.font = &bold;
  }
  owner->look().draw_label(
      text_context, text(), gfx::Rect{text_left, frame.y0, frame.x1, frame.y1},
      is_selected() ? sel_back_color_ : background, {},
      layout::Alignment{.horizontal = layout::HorizontalAlignment::left,
                        .vertical = layout::VerticalAlignment::middle},
      &text_color);
}

}  // namespace beezer_app
