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

#include <beezer/image_button.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/draw_utils.hpp>
#include <beezer/ui_constants.hpp>

#include <Errors.h>
#include <SupportDefs.h>
#include <libngui/Bitmap.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/Handler.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Palette.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Paint.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <utility>

namespace beezer_app {

namespace {

constexpr float icon_size = 20;

}  // namespace

ImageButton::ImageButton(gfx::Rect frame, const char* name, const char* text,
                         SharedBitmap small_icon, SharedBitmap disabled,
                         std::unique_ptr<BMessage> message, bool pop_up_menu,
                         const gfx::Color& bg_color, TextPosition text_pos,
                         bool borders, bool small_font, bool hover_highlight,
                         BResizingMode resize_mask, BViewFlags flags)
    : BView(frame, name, resize_mask, flags),
      button_text_(text != nullptr ? text : ""),
      handler_(nullptr),
      click_bitmap_(std::move(small_icon)),
      disabled_bitmap_(std::move(disabled)),
      click_message_(std::move(message)),
      back_color_(bg_color),
      drawing_triangle_(false),
      pop_up_menu_(pop_up_menu),
      is_pushed_(false),
      is_enabled_(true),
      is_clickable_(true),
      borders_(borders),
      small_font_(small_font),
      hover_highlight_(hover_highlight),
      mouse_inside_(false),
      text_position_(text_pos) {
  init_object();
}

ImageButton::ImageButton(const char* name, const char* text,
                         SharedBitmap small_icon, SharedBitmap disabled,
                         std::unique_ptr<BMessage> message, bool pop_up_menu,
                         const gfx::Color& bg_color, TextPosition text_pos,
                         bool borders, bool small_font, bool hover_highlight)
    : BView(name, BViewFlag::WillDraw),
      button_text_(text != nullptr ? text : ""),
      handler_(nullptr),
      click_bitmap_(std::move(small_icon)),
      disabled_bitmap_(std::move(disabled)),
      click_message_(std::move(message)),
      back_color_(bg_color),
      drawing_triangle_(false),
      pop_up_menu_(pop_up_menu),
      is_pushed_(false),
      is_enabled_(true),
      is_clickable_(true),
      borders_(borders),
      small_font_(small_font),
      hover_highlight_(hover_highlight),
      mouse_inside_(false),
      text_position_(text_pos) {
  init_object();
}

void ImageButton::init_object() {
  margin_width_ = 5;
  margin_height_ = 4;

  BFont font;
  GetFont(&font);
  if (font.Size() > 10.0F) {
    font.SetSize(10.0F);
    SetFont(font);
  }
  FontHeight font_height{};
  GetFontHeight(&font_height);
  font_placement_ = std::ceil(font_height.ascent + font_height.descent) - 1;

  // Calculate the tinted colors for our edges
  light_edge_ = white_color;
  light_edge2_ = offset_color(back_color_, -40);
  dark_edge1_ = TintColor(back_color_, kDarken2Tint);
  dark_edge2_ = TintColor(back_color_, kDarken4Tint);

  SetViewColor(back_color_);
}

ImageButton::~ImageButton() = default;

gfx::Rect ImageButton::triangle_rect() const {
  const gfx::Rect bounds = Bounds();
  return {.x0 = bounds.x1 - context_width - 2,
          .y0 = bounds.y0,
          .x1 = bounds.x1,
          .y1 = bounds.y1};
}

void ImageButton::Draw(DrawContext& context) {
  gfx::Canvas& canvas = context.canvas;
  const gfx::Rect bounds = Bounds();
  const bool pushed =
      is_pushed_ && mouse_inside_ && is_enabled_ && is_clickable_;

  canvas.FillRect(bounds, gfx::Paint{.color = back_color_});
  if (pushed || !hover_highlight_ || mouse_inside_) {
    draw_outside_edge(canvas, bounds);
    draw_shiny_edge(canvas, bounds, pushed && !drawing_triangle_);
  }

  // Pressed, the icon and the text move one pixel to the right and down
  const float shift = pushed && !drawing_triangle_ ? 1 : 0;
  const float content_width =
      bounds.Width() - (pop_up_menu_ ? context_width : 0);

  draw_icon(canvas, content_width, shift);
  draw_label(context, content_width, shift);

  if (pop_up_menu_) {
    draw_context_menu_triangle(
        canvas, {.x = bounds.x1 - context_width +
                      (drawing_triangle_ && pushed ? 1.0F : 0.0F),
                 .y = std::floor((bounds.Height() / 2.0F) - 5) +
                      (drawing_triangle_ && pushed ? 1.0F : 0.0F)});
  }

  if (pushed && borders_) {
    draw_pushed_shade(canvas, bounds);
  }
}

void ImageButton::draw_icon(gfx::Canvas& canvas, float content_width,
                            float shift) const {
  // The bitmap of the state (enabled or not), or the other one if it is
  // missing
  const BBitmap* preferred =
      is_enabled_ ? click_bitmap_.get() : disabled_bitmap_.get();
  const BBitmap* fallback =
      is_enabled_ ? disabled_bitmap_.get() : click_bitmap_.get();
  const BBitmap* icon = preferred != nullptr ? preferred : fallback;
  float icon_x = margin_width_;
  if (text_position_ == below_icon && !button_text_.empty()) {
    icon_x = std::floor((content_width / 2.0F) - (icon_size / 2.0F));
  }
  if (icon != nullptr) {
    const gfx::Rect pixels = icon->Bounds();
    canvas.DrawImage(
        icon->Image(),
        {.x0 = 0, .y0 = 0, .x1 = pixels.Width(), .y1 = pixels.Height()},
        {.x0 = icon_x + shift,
         .y0 = margin_height_ + shift,
         .x1 = icon_x + shift + icon_size,
         .y1 = margin_height_ + shift + icon_size});
  }
}

void ImageButton::draw_label(DrawContext& context, float content_width,
                             float shift) const {
  if (button_text_.empty()) {
    return;
  }
  gfx::Point where{};
  const bool has_icon = click_bitmap_ || disabled_bitmap_;
  if (text_position_ == right_of_icon) {
    where = {.x = has_icon ? (2 * margin_width_) + icon_size : margin_width_,
             .y = margin_height_ + font_placement_};
  } else {
    where = {
        .x = std::floor((content_width / 2.0F) -
                        (StringWidth(button_text_) / 2.0F)),
        .y = (has_icon ? icon_size + margin_height_ + 1 : margin_height_ + 1) +
             font_placement_};
  }
  where.x += shift;
  where.y += shift;

  if (!is_enabled_) {
    // Be's engraved look of a disabled label
    const gfx::Color white = white_color;
    Look().DrawLabel(context, button_text_, back_color_, {},
                     {.x = where.x + 1, .y = where.y + 1}, &white);
  }
  const gfx::Color text_color =
      is_enabled_ ? black_color : TintColor(back_color_, kDisabledLabelTint);
  Look().DrawLabel(context, button_text_, back_color_, {}, where, &text_color);
}

void ImageButton::draw_pushed_shade(gfx::Canvas& canvas,
                                    const gfx::Rect& bounds) const {
  // Darkening the pushed down button (only when borders are on); Haiku's
  // version subtracted 25 from each component (B_OP_SUBTRACT)
  gfx::Rect inside = drawing_triangle_ ? triangle_rect() : bounds;
  if (pop_up_menu_ && !drawing_triangle_) {
    inside.x1 -= context_width + 3;
  }
  inside = {.x0 = inside.x0 + 2,
            .y0 = inside.y0 + 2,
            .x1 = inside.x1 - 2,
            .y1 = inside.y1 - 2};
  canvas.FillRect(inside,
                  gfx::Paint{.color = gfx::Color{
                                 .r = 0, .g = 0, .b = 0, .a = 25.0F / 255.0F}});
}

void ImageButton::draw_outside_edge(gfx::Canvas& canvas,
                                    const gfx::Rect& bounds) {
  if (!borders_) {
    return;
  }

  const float right = bounds.x1 - 1;
  const float bottom = bounds.y1 - 1;
  draw_pixel_line(canvas, 0, 0, right, 0, dark_edge2_);
  draw_pixel_line(canvas, 0, bottom, right, bottom, dark_edge2_);
  draw_pixel_line(canvas, 0, 0, 0, bottom, dark_edge2_);
  draw_pixel_line(canvas, right, 0, right, bottom, dark_edge2_);
  draw_pixel_line(canvas, 0, 0, right, 0, dark_edge1_);
  draw_pixel_line(canvas, 0, 0, 0, bottom, dark_edge1_);
}

void ImageButton::draw_shiny_edge(gfx::Canvas& canvas, const gfx::Rect& bounds,
                                  bool is_pressing) {
  // Draw the four edges. isPressing determines which color goes to which edge
  // (to give pressed effect)
  if (!borders_) {
    return;
  }

  const float right = bounds.x1 - 1;
  const float bottom = bounds.y1 - 1;
  if (!is_pressing) {
    draw_pixel_line(canvas, 1, 1, right - 1, 1, light_edge_);
    draw_pixel_line(canvas, 1, 1, 1, bottom - 1, light_edge_);
    draw_pixel_line(canvas, 2, bottom - 1, right - 1, bottom - 1, light_edge2_);
    draw_pixel_line(canvas, right - 1, 1, right - 1, bottom - 1, light_edge2_);

    // Draw popup menu separator line
    if (pop_up_menu_) {
      const float x = right - context_width - 3;
      draw_pixel_line(canvas, x, 1, x, bottom - 1, light_edge2_);
      draw_pixel_line(canvas, x + 1, 0, x + 1, bottom - 1, dark_edge1_);
      draw_pixel_line(canvas, x + 2, 1, x + 2, bottom - 1, light_edge_);
    }
  } else {
    draw_pixel_line(canvas, 1, 1, right - 1, 1, dark_edge2_);
    draw_pixel_line(canvas, 1, 1, 1, bottom - 1, dark_edge2_);
    draw_pixel_line(canvas, 1, bottom, right, bottom, light_edge_);
    draw_pixel_line(canvas, right, 1, right, bottom - 1, light_edge_);
    draw_pixel_line(canvas, 2, bottom - 1, right - 1, bottom - 1, back_color_);
    draw_pixel_line(canvas, right - 1, 1, right - 1, bottom - 1, back_color_);
  }
}

void ImageButton::draw_context_menu_triangle(gfx::Canvas& canvas,
                                             gfx::Point top_left) {
  // Draws the down-pointing triangle: its outline, then a light edge on the
  // upper and the left side and a darker one on the right side
  const gfx::Color slightly_darker = offset_color(dark_edge1_, -30);
  const auto points = std::to_array<gfx::Point>(
      {{.x = top_left.x + 0.5F, .y = top_left.y + 0.5F},
       {.x = top_left.x + 8.5F, .y = top_left.y + 0.5F},
       {.x = top_left.x + 4.5F, .y = top_left.y + 9.5F}});
  canvas.StrokePolyline(points, true, gfx::Paint{.color = slightly_darker});
  draw_pixel_line(canvas, top_left.x + 1, top_left.y + 1, top_left.x + 7,
                  top_left.y + 1, light_edge_);
  const auto light = std::to_array<gfx::Point>(
      {{.x = top_left.x + 2.5F, .y = top_left.y + 2.5F},
       {.x = top_left.x + 4.5F, .y = top_left.y + 7.5F}});
  canvas.StrokePolyline(light, false, gfx::Paint{.color = light_edge_});
  const auto dark = std::to_array<gfx::Point>(
      {{.x = top_left.x + 6.5F, .y = top_left.y + 2.5F},
       {.x = top_left.x + 5.5F, .y = top_left.y + 6.5F}});
  canvas.StrokePolyline(dark, false,
                        gfx::Paint{.color = offset_color(light_edge2_, -18)});
}

void ImageButton::MouseMoved(gfx::Point /*point*/, BMouseTransit transit,
                             const BMessage* /*dragInfo*/) {
  // NewGUI port: the transit tells whether the mouse is over the button; while
  // a button is pressed the view gets the moves outside as well (the mask of
  // MouseDown())
  const bool inside =
      transit == BMouseTransit::Entered || transit == BMouseTransit::Inside;
  if (inside && Window() != nullptr && !Window()->IsActive() && !is_pushed_) {
    return;
  }

  if (inside != mouse_inside_) {
    mouse_inside_ = inside;
    Invalidate();
  }
}

void ImageButton::MouseDown(gfx::Point point) {
  if (!is_clickable_ || !is_enabled_) {
    return;
  }

  SetMouseEventMask(BEventMask::Pointer);

  drawing_triangle_ =
      pop_up_menu_ && borders_ && triangle_rect().Contains(point);
  is_pushed_ = true;
  mouse_inside_ = true;
  Invalidate();

  if (drawing_triangle_ && context_menu_) {
    show_context_menu();
  }
}

void ImageButton::MouseUp(gfx::Point point) {
  if (!is_pushed_) {
    return;
  }

  const bool was_triangle = drawing_triangle_;
  is_pushed_ = false;
  drawing_triangle_ = false;
  mouse_inside_ = Bounds().Contains(point);
  Invalidate();

  // A click in the triangle shows the menu (MouseDown()), it does not invoke
  // the button
  if (!mouse_inside_ || was_triangle || !is_enabled_ ||
      click_message_ == nullptr) {
    return;
  }

  const BMessenger target =
      handler_ != nullptr ? BMessenger(handler_) : BMessenger(Window());
  (void)target.SendMessage(*click_message_);
}

void ImageButton::WindowActivated(bool state) {
  if (!state && mouse_inside_) {
    mouse_inside_ = false;
    Invalidate();
  }
  BView::WindowActivated(state);
}

void ImageButton::show_context_menu() {
  if (context_menu_ == nullptr) {
    return;
  }

  // Below the button, at its left edge
  const gfx::Point screen_pt =
      ConvertToScreen(gfx::Point{.x = 1, .y = Bounds().Height() + 1});
  const BMessenger target =
      handler_ != nullptr ? BMessenger(handler_) : BMessenger(Window());
  const BPopUpMenu::GoOptions options;
  (void)context_menu_->Go(
      screen_pt, options, [this, target](BMenuItem* selected_item) {
        is_pushed_ = false;
        drawing_triangle_ = false;
        Invalidate();
        if (selected_item == nullptr || selected_item->Message() == nullptr) {
          return;
        }

        // Some times the caller might need the source (see MainWindow's
        // msg_recent_extract_item, it needs source)
        BMessage msg(*selected_item->Message());
        (void)msg.AddPointer("source", selected_item);
        (void)target.SendMessage(msg);
      });
}

void ImageButton::GetPreferredSize(float* width, float* height) {
  // NewGUI port: sizes are pixel counts (Haiku's one less)
  const bool has_icon = click_bitmap_ || disabled_bitmap_;
  const float text_width = button_text_.empty() ? 0 : StringWidth(button_text_);
  if (button_text_.empty()) {
    *height = has_icon ? margin_height_ + icon_size + margin_height_
                       : (2 * margin_height_) + font_placement_ + 3;
    *width = margin_width_ + icon_size + margin_width_;
    return;
  }

  if (text_position_ == right_of_icon) {
    *height = has_icon ? margin_height_ + icon_size + margin_height_
                       : (2 * margin_height_) + font_placement_ + 3;
    *width = 2 * margin_width_ + icon_size + margin_width_ +
             std::ceil(text_width) + 1;
    return;
  }

  *height = has_icon ? (2 * margin_height_) + icon_size + font_placement_ + 3
                     : (2 * margin_height_) + font_placement_ + 3;
  if (!borders_) {
    *height -= 4;
  }

  // NewGUI port: from the text and the icon alone (Haiku's version started from
  // the frame's width, which a layout would grow with each round)
  *width = std::fmax(std::ceil(text_width) + (2 * margin_width_),
                     icon_size + (2 * margin_width_));
  if (pop_up_menu_) {
    *width += context_width;
  }
}

void ImageButton::set_target(const BHandler* handler) { handler_ = handler; }

void ImageButton::set_context_menu(std::unique_ptr<BPopUpMenu> context_menu) {
  context_menu_ = std::move(context_menu);
}

void ImageButton::set_border_padding(float horizontal, float vertical) {
  margin_width_ = horizontal;
  margin_height_ = vertical;
}

void ImageButton::get_border_padding(float* horizontal, float* vertical) {
  *horizontal = margin_width_;
  *vertical = margin_height_;
}

void ImageButton::set_enabled(bool enable) {
  if (enable == is_enabled_) {
    return;
  }

  is_enabled_ = enable;
  Invalidate();
}

bool ImageButton::is_enabled() const { return is_enabled_; }

void ImageButton::set_message(std::unique_ptr<BMessage> msg) {
  click_message_ = std::move(msg);
}

BMessage* ImageButton::message() const { return click_message_.get(); }

void ImageButton::set_clickable(bool clickable) { is_clickable_ = clickable; }

bool ImageButton::is_clickable() const { return is_clickable_; }

status_t ImageButton::set_margin(float width, float height) {
  margin_width_ = width;
  margin_height_ = height;
  return B_OK;
}

void ImageButton::get_margin(float* width, float* height) {
  *width = margin_width_;
  *height = margin_height_;
}

}  // namespace beezer_app
