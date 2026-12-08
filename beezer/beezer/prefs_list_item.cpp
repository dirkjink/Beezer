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

#include <beezer/draw_utils.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/ui_constants.hpp>

#include <libngui/Bitmap.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>

#include <algorithm>

PrefsListItem::PrefsListItem(const char* text, SharedBitmap bmp, bool makeBold)
    : BStringItem(text), m_makeBold(makeBold), m_bitmap(std::move(bmp)) {
  m_selTextColor =
      _prefs_interface.FindColorDef(kPfActFore, K_ACTIVE_FORE_COLOR);
  m_selBackColor =
      _prefs_interface.FindColorDef(kPfActBack, K_ACTIVE_SELECT_COLOR);
}

PrefsListItem::~PrefsListItem() {}

void PrefsListItem::Update(BView* owner, const TextSystem& text,
                           const BFont* font) {
  // Room for the icon, else a little more than a line (Haiku's version set the
  // heights)
  BStringItem::Update(owner, text, font);
  if (m_bitmap) {
    SetHeight(std::max(m_bitmap->Bounds().Height() + 8, Height() + 8));
  } else {
    SetHeight(Height() + 6);
  }
}

void PrefsListItem::DrawItem(BView* owner, DrawContext& context,
                             gfx::Rect frame, const gfx::Color& /*textColor*/,
                             bool complete) {
  gfx::Canvas& canvas = context.canvas;
  gfx::Color background = owner->ViewColor().value_or(K_BACKGROUND_COLOR);
  if (IsSelected() || complete) {
    gfx::Color color = IsSelected() ? m_selBackColor : background;
    canvas.FillRect(frame, gfx::Paint{.color = color});

    // lighten top 2 lines, darken bottom 2 lines (cool effect!!)
    const float right = frame.x1 - 1;
    DrawPixelLine(canvas, frame.x0, frame.y0, right, frame.y0,
                  TintColor(color, kLighten2Tint));
    DrawPixelLine(canvas, frame.x0, frame.y0 + 1, right, frame.y0 + 1,
                  TintColor(color, kLighten1Tint));
    gfx::Color specialDark1 = OffsetColor(TintColor(color, kDarken1Tint), 10);
    DrawPixelLine(canvas, frame.x0, frame.y1 - 2, right, frame.y1 - 2,
                  specialDark1);
    DrawPixelLine(canvas, frame.x0, frame.y1 - 1, right, frame.y1 - 1,
                  OffsetColor(specialDark1, -20));
  }

  gfx::Color textColor = K_BLACK_COLOR;
  if (IsEnabled() == false) {
    textColor = gfx::Color::FromRgba8(182, 182, 182, 255);
  } else if (IsSelected()) {
    textColor = m_selTextColor;
  }

  float textLeft = frame.x0 + 6;
  if (m_bitmap) {
    // Draw bitmap at the left, the string right of it
    const gfx::Rect pixels = m_bitmap->Bounds();
    const float y =
        std::round(frame.y0 + (frame.Height() - pixels.Height()) / 2);
    canvas.DrawImage(
        m_bitmap->Image(), {0, 0, pixels.Width(), pixels.Height()},
        {frame.x0 + 6, y, frame.x0 + 6 + pixels.Width(), y + pixels.Height()});
    textLeft += pixels.Width() + 6;
  }

  // The selected item in the bold font, if it was asked for (makeBold), as in
  // Haiku's version
  const BFont bold = BFont::Bold();
  DrawContext textContext = context;
  if (m_makeBold && IsSelected()) {
    textContext.font = &bold;
  }
  owner->Look().DrawLabel(
      textContext, Text(), gfx::Rect{textLeft, frame.y0, frame.x1, frame.y1},
      IsSelected() ? m_selBackColor : background, {},
      BAlignment{BHorizontalAlignment::Left, BVerticalAlignment::Middle},
      &textColor);
}
