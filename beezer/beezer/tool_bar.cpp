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

#include <beezer/tool_bar.hpp>

#include <beezer/draw_utils.hpp>
#include <beezer/image_button.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/ui_constants.hpp>

#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Rect.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

ToolBar::ToolBar(gfx::Rect frame, const char* name,
                 const gfx::Color& back_color)
    : BView(frame, name,
            BResizingMode{.horizontal = BHorizontalFollow::LeftRight,
                          .vertical = BVerticalFollow::Top},
            BViewFlag::WillDraw),

      pt_to_draw_{.x = mk_border, .y = mk_border},

      horiz_gap_((int32)mk_horiz_spacing),
      vert_gap_((int32)mk_vert_spacing),
      un_hidden_height_(frame.Height() - mk_vert_spacing),
      back_color_(back_color),
      light_edge_(white_color) {
  // NewGUI port: the colors are known at once (Haiku's version set them when
  // attached), the separators need them before
  SetViewColor(back_color_);
  dark_edge1_ = offset_color(TintColor(back_color_, kDarken1Tint), -10);
  dark_edge2_ = TintColor(back_color_, kDarken2Tint);
  dark_edge3_ = TintColor(back_color_, kDarken3Tint);
}

ToolBar::~ToolBar() = default;

void ToolBar::AttachedToWindow() {
  SetViewColor(back_color_);
  Inherited::AttachedToWindow();
}

ImageButton* ToolBar::add_item(std::unique_ptr<ImageButton> button) {
  if (!button) {
    return nullptr;
  }

  ImageButton* added = button.get();
  n_buttons_++;
  button_list_.AddItem(added);
  AddChild(std::move(button));
  added->MoveTo(pt_to_draw_);
  pt_to_draw_.x += added->Frame().Width() + static_cast<float>(horiz_gap_);
  return added;
}

void ToolBar::Draw(DrawContext& context) { render_edges(context.canvas); }

void ToolBar::render_edges(gfx::Canvas& canvas) {
  const gfx::Rect bounds(Bounds());
  const float right = bounds.x1 - 1;
  const float bottom = bounds.y1 - 1;
  const gfx::Color mid_col = offset_color(dark_edge1_, 20);
  const gfx::Color mid_col_dark = dark_edge2_;

  float right_limit = 0.0F;
  if (!is_hidden_ &&
      !prefs_interface.find_bool_def(pf_full_length_bars, false)) {
    right_limit = pt_to_draw_.x - 3;
  } else {
    right_limit = right;
  }

  // Draw the dark borders first
  draw_pixel_line(canvas, 0, bottom, right, bottom, mid_col_dark);
  draw_pixel_line(canvas, 0, bottom - 1, right_limit, bottom - 1, mid_col);

  // Draw the light edges
  draw_pixel_line(canvas, 0, 0, 0, bottom - 1, light_edge_);
  draw_pixel_line(canvas, 0, 0, right_limit, 0, light_edge_);
}

BView* ToolBar::add_separator_view(float x, float top, float bottom_inset,
                                   const gfx::Color& color, const char* name) {
  // A view one pixel wide from top to the bottom less bottomInset (Haiku's
  // inclusive frames)
  auto view = std::make_unique<BView>(
      gfx::Rect{
          .x0 = x, .y0 = top, .x1 = x + 1, .y1 = Bounds().y1 - bottom_inset},
      name, kFollowLeftTop, BViewFlag::WillDraw);
  view->SetViewColor(color);
  BView* added = view.get();
  AddChild(std::move(view));
  return added;
}

float ToolBar::add_separator_item(bool final_separator) {
  const gfx::Color mid_col = offset_color(dark_edge1_, 20);
  const float x_pt = pt_to_draw_.x;

  BView* sep_view_edge1 =
      add_separator_view(pt_to_draw_.x, 1, 2, mid_col, "Toolbar:Separator");
  pt_to_draw_.x++;

  BView* sep_view =
      add_separator_view(pt_to_draw_.x, 0, 1, dark_edge2_, "ToolBar:Separator");
  pt_to_draw_.x++;

  if (!final_separator) {
    BView* sep_view_edge2 = add_separator_view(pt_to_draw_.x, 0, 1, light_edge_,
                                               "ToolBar:SeparatorEdge");
    pt_to_draw_.x++;
    separator_list_.AddItem(sep_view_edge2);
  }

  if (final_separator) {
    final_sep_edge_ = sep_view_edge1;
    final_sep_ = sep_view;

    // If full length bars are needed by user then hide the final separators
    if (prefs_interface.find_bool_def(pf_full_length_bars, false)) {
      final_sep_edge_->Hide();
      final_sep_->Hide();
    }
  }

  separator_list_.AddItem(sep_view);
  separator_list_.AddItem(sep_view_edge1);

  pt_to_draw_.x++;
  return x_pt;  // Return the floating-point x coordinate
}

gfx::Rect ToolBar::inner_frame() {
  const gfx::Rect bounds(Bounds());
  return {.x0 = bounds.x0,
          .y0 = bounds.y0,
          .x1 = bounds.x0 + pt_to_draw_.x,
          .y1 = bounds.y1};
}

void ToolBar::MouseDown(gfx::Point point) {
  // Right click detection
  const BMessage* message = Window()->CurrentMessage();
  if (message != nullptr && message->GetInt32("buttons", 0) == 2) {
    toggle();
  }

  Inherited::MouseDown(point);
}

void ToolBar::toggle() {
  const int32 button_count = button_list_.CountItems();
  const int32 seperator_count = separator_list_.CountItems();
  if (!is_hidden_) {
    for (int32 i = 0L; i < button_count; i++) {
      static_cast<ImageButton*>(button_list_.ItemAtFast(i))->Hide();
    }

    for (int32 i = 0L; i < seperator_count; i++) {
      static_cast<BView*>(separator_list_.ItemAtFast(i))->Hide();
    }

    ResizeBy(0, -un_hidden_height_);
  } else {
    for (int32 i = 0L; i < button_count; i++) {
      static_cast<ImageButton*>(button_list_.ItemAtFast(i))->Show();
    }

    for (int32 i = 0L; i < seperator_count; i++) {
      static_cast<BView*>(separator_list_.ItemAtFast(i))->Show();
    }

    ResizeBy(0, un_hidden_height_);
  }

  is_hidden_ = !is_hidden_;
  Invalidate();

  // Inform the window about our state change
  BMessage notifier_message(msg_toolbar_toggled);
  (void)notifier_message.AddBool(hidden_field, is_hidden_);
  (void)notifier_message.AddFloat(bar_height_field, un_hidden_height_);
  (void)Window()->PostMessage(notifier_message);
}

bool ToolBar::is_shown() const { return !is_hidden_; }

void ToolBar::set_enabled(bool enable) {
  if (is_enabled_ == enable) {
    return;
  }

  is_enabled_ = enable;
  const int32 button_count = button_list_.CountItems();
  for (int32 i = 0L; i < button_count; i++) {
    static_cast<ImageButton*>(button_list_.ItemAtFast(i))
        ->set_enabled(is_enabled_);
  }
}

bool ToolBar::is_enabled() const { return is_enabled_; }

float ToolBar::height() const {
  if (is_hidden_) {
    return Frame().Height() - static_cast<float>(vert_gap_);
  }
  return Frame().Height();
}

void ToolBar::redraw() {
  // Called when preferences have changed
  if (final_sep_edge_ == nullptr || final_sep_ == nullptr) {
    return;
  }

  // If full length bars are needed by user then hide the final separators
  if (prefs_interface.find_bool_def(pf_full_length_bars, false)) {
    final_sep_edge_->Hide();
    final_sep_->Hide();
  } else {
    final_sep_edge_->Show();
    final_sep_->Show();
  }

  Invalidate();
}

}  // namespace beezer_app
