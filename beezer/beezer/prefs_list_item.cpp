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

#include <libngui/ControlLook.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Palette.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Paint.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace beezer_app {

PrefsListItem::PrefsListItem(const char* text, SharedBitmap bmp, bool make_bold)
    : BStringItem(text), make_bold_(make_bold), bitmap_(std::move(bmp)) {
  sel_text_color_ =
      prefs_interface.find_color_def(pf_act_fore, active_fore_color);
  sel_back_color_ =
      prefs_interface.find_color_def(pf_act_back, active_select_color);
}

PrefsListItem::~PrefsListItem() = default;

void PrefsListItem::Update(BView* owner, const TextSystem& text,
                           const BFont* font) {
  // Room for the icon, else a little more than a line (Haiku's version set the
  // heights)
  BStringItem::Update(owner, text, font);
  if (bitmap_) {
    SetHeight(std::max(bitmap_->Bounds().Height() + 8, Height() + 8));
  } else {
    SetHeight(Height() + 6);
  }
}

void PrefsListItem::DrawItem(BView* owner, DrawContext& context,
                             gfx::Rect frame, const gfx::Color& /*textColor*/,
                             bool complete) {
  gfx::Canvas& canvas = context.canvas;
  gfx::Color const background = owner->ViewColor().value_or(background_color);
  if (IsSelected() || complete) {
    gfx::Color const color = IsSelected() ? sel_back_color_ : background;
    canvas.FillRect(frame, gfx::Paint{.color = color});

    // lighten top 2 lines, darken bottom 2 lines (cool effect!!)
    const float right = frame.x1 - 1;
    draw_pixel_line(canvas, frame.x0, frame.y0, right, frame.y0,
                    TintColor(color, kLighten2Tint));
    draw_pixel_line(canvas, frame.x0, frame.y0 + 1, right, frame.y0 + 1,
                    TintColor(color, kLighten1Tint));
    gfx::Color const special_dark1 =
        offset_color(TintColor(color, kDarken1Tint), 10);
    draw_pixel_line(canvas, frame.x0, frame.y1 - 2, right, frame.y1 - 2,
                    special_dark1);
    draw_pixel_line(canvas, frame.x0, frame.y1 - 1, right, frame.y1 - 1,
                    offset_color(special_dark1, -20));
  }

  gfx::Color text_color = black_color;
  if (!IsEnabled()) {
    text_color = gfx::Color::FromRgba8(182, 182, 182, 255);
  } else if (IsSelected()) {
    text_color = sel_text_color_;
  }

  float text_left = frame.x0 + 6;
  if (bitmap_) {
    // Draw bitmap at the left, the string right of it
    const gfx::Rect pixels = bitmap_->Bounds();
    const float y =
        std::round(frame.y0 + ((frame.Height() - pixels.Height()) / 2));
    canvas.DrawImage(
        bitmap_->Image(),
        {.x0 = 0, .y0 = 0, .x1 = pixels.Width(), .y1 = pixels.Height()},
        {.x0 = frame.x0 + 6,
         .y0 = y,
         .x1 = frame.x0 + 6 + pixels.Width(),
         .y1 = y + pixels.Height()});
    text_left += pixels.Width() + 6;
  }

  // The selected item in the bold font, if it was asked for (makeBold), as in
  // Haiku's version
  const BFont bold = BFont::Bold();
  DrawContext text_context = context;
  if (make_bold_ && IsSelected()) {
    text_context.font = &bold;
  }
  owner->Look().DrawLabel(
      text_context, Text(),
      gfx::Rect{
          .x0 = text_left, .y0 = frame.y0, .x1 = frame.x1, .y1 = frame.y1},
      IsSelected() ? sel_back_color_ : background, {},
      BAlignment{.horizontal = BHorizontalAlignment::Left,
                 .vertical = BVerticalAlignment::Middle},
      &text_color);
}

}  // namespace beezer_app
