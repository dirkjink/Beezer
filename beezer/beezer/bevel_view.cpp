/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#include <beezer/bevel_view.hpp>

#include <beezer/draw_utils.hpp>
#include <beezer/ui_constants.hpp>

#include <libngui/ControlLook.hpp>
#include <libngui/Palette.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Rect.hpp>

namespace beezer_app {

BevelView::BevelView(gfx::Rect frame, const char* name, BevelType bevel_mode,
                     BResizingMode resize_mask, BViewFlags flags)
    : BView(frame, name, resize_mask,
            flags | BViewFlag::WillDraw | BViewFlag::FrameEvents),
      bevel_type_(bevel_mode) {
  set_colors(background_color);
}

void BevelView::set_colors(const gfx::Color& back_color) {
  // Set up colors and edges
  switch (bevel_type_) {
    case bt_deep:
    case bt_inset:
      dark_edge1_ = TintColor(back_color, kDarken2Tint);
      dark_edge2_ = TintColor(back_color, kDarken3Tint);
      light_edge_ = white_color;
      edge_thickness_ =
          bevel_type_ == bt_inset ? bt_inset_thickness : bt_deep_thickness;
      break;

    case bt_outset:
      dark_edge1_ = white_color;
      dark_edge2_ = TintColor(back_color, kDarken3Tint);
      light_edge_ = TintColor(back_color, kDarken2Tint);
      edge_thickness_ = bt_outset_thickness;
      break;

    case bt_bulge:
      light_edge_ = TintColor(back_color, kDarken3Tint);
      dark_edge2_ = TintColor(back_color, kDarken2Tint);
      dark_edge1_ = TintColor(back_color, kLighten1Tint);
      edge_thickness_ = bt_bulge_thickness;
      break;

    case bt_no_bevel:
      break;
  }
}

void BevelView::Draw(DrawContext& context) {
  gfx::Canvas& canvas = context.canvas;
  const gfx::Rect bounds = Bounds();
  const float right = bounds.x1 - 1;
  const float bottom = bounds.y1 - 1;

  // Draw the edges based on the type of edge specified
  switch (bevel_type_) {
    case bt_no_bevel:
      break;

    case bt_deep:
    case bt_bulge: {
      draw_pixel_rect(canvas, 1, 1, right - 1, bottom - 1, dark_edge2_);
      draw_pixel_line(canvas, 0, 0, right, 0, dark_edge1_);
      draw_pixel_line(canvas, 0, 0, 0, bottom, dark_edge1_);
      draw_pixel_line(canvas, right, 0, right, bottom, light_edge_);
      draw_pixel_line(canvas, 0, bottom, right, bottom, light_edge_);
      break;
    }

    case bt_inset:
    case bt_outset: {
      draw_pixel_rect(canvas, 0, 0, right, bottom,
                      bevel_type_ == bt_inset ? light_edge_
                                              : offset_color(light_edge_, 30));
      draw_pixel_line(canvas, 0, 0, right, 0, dark_edge1_);
      draw_pixel_line(canvas, 0, 0, 0, bottom, dark_edge1_);
      break;
    }
  }
}

void BevelView::FrameResized(float new_width, float new_height) {
  // The edges move with the size
  Invalidate();
  BView::FrameResized(new_width, new_height);
}

float BevelView::edge_thickness() const { return edge_thickness_; }

void BevelView::AttachedToWindow() {
  if (Parent() != nullptr) {
    const gfx::Color parent_color =
        Parent()->ViewColor().value_or(background_color);
    SetViewColor(parent_color);
    set_colors(parent_color);
  }

  BView::AttachedToWindow();
}

}  // namespace beezer_app
