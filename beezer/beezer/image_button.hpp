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

#pragma once

#include <beezer/bitmap_pool.hpp>
#include <beezer/namespaces.hpp>

#include <SupportDefs.h>
#include <libbeezer/newgui.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <memory>
#include <string>

namespace beezer_app {

// NewGUI port: the button draws with NewGUI's canvas (Draw(DrawContext&)) and
// its look's labels; it keeps Haiku's version's appearance (Be's raised edges
// when the mouse is over it, sunken and darker while pressed, the icon above or
// left of the text, a triangle for the menu) and its interface, with ownership
// in the signatures (the message, the context menu) and shared bitmaps. A click
// sends a copy of the message to the target, else to the window.

const float context_width = 14;

enum TextPosition { right_of_icon, below_icon };

class ImageButton : public View {
 public:
  ImageButton(gfx::Rect frame, const char* name, const char* text,
              SharedBitmap small_icon, SharedBitmap disabled,
              std::unique_ptr<Message> message, bool pop_up_menu,
              const gfx::Color& bg_color, TextPosition text_pos = below_icon,
              bool borders = true, bool small_font = true,
              bool hover_highlight = true,
              ResizingMode resize_mask = follow_left_top,
              ViewFlags flags = ViewFlag::will_draw);
  // For layouts: the size comes from get_preferred_size() (Haiku's version had
  // a frame only)
  ImageButton(const char* name, const char* text, SharedBitmap small_icon,
              SharedBitmap disabled, std::unique_ptr<Message> message,
              bool pop_up_menu, const gfx::Color& bg_color,
              TextPosition text_pos = below_icon, bool borders = true,
              bool small_font = true, bool hover_highlight = true);

  // Inherited hooks
  void draw(look::DrawContext& context) override;
  void mouse_moved(gfx::Point point, MouseTransit transit,
                   const Message* drag_info) override;
  void mouse_down(gfx::Point point) override;
  void mouse_up(gfx::Point point) override;
  void get_preferred_size(float* width, float* height) override;
  void window_activated(bool state) override;

  // Additional hooks
  virtual void set_target(const Handler* handler);
  virtual void set_context_menu(
      std::unique_ptr<widgets::PopUpMenu> context_menu);
  virtual void set_border_padding(float horizontal, float vertical);
  virtual void get_border_padding(float* horizontal, float* vertical);
  virtual void set_enabled(bool enable);
  [[nodiscard]] virtual bool is_enabled() const;
  virtual void set_message(std::unique_ptr<Message> msg);
  [[nodiscard]] virtual Message* message() const;
  virtual void set_clickable(bool clickable);
  [[nodiscard]] virtual bool is_clickable() const;
  virtual status_t set_margin(float width, float height);
  virtual void get_margin(float* width, float* height);

 protected:
  // Protected hooks
  virtual void draw_outside_edge(gfx::Canvas& canvas, const gfx::Rect& bounds);
  virtual void draw_shiny_edge(gfx::Canvas& canvas, const gfx::Rect& bounds,
                               bool is_pressing);
  virtual void draw_context_menu_triangle(gfx::Canvas& canvas,
                                          gfx::Point top_left_point);
  virtual void show_context_menu();
  [[nodiscard]] gfx::Rect triangle_rect() const;
  // The parts of Draw(): shift moves the content of a pressed button
  void draw_icon(gfx::Canvas& canvas, float content_width, float shift) const;
  void draw_label(look::DrawContext& context, float content_width,
                  float shift) const;
  void draw_pushed_shade(gfx::Canvas& canvas, const gfx::Rect& bounds) const;
  void init_object();

  // Protected members
  std::string button_text_;
  const Handler* handler_;
  SharedBitmap click_bitmap_, disabled_bitmap_;
  std::unique_ptr<Message> click_message_;
  std::unique_ptr<widgets::PopUpMenu> context_menu_;
  gfx::Color back_color_, dark_edge1_{}, dark_edge2_{}, light_edge_{},
      light_edge2_{};
  bool drawing_triangle_, pop_up_menu_, is_pushed_, is_enabled_, is_clickable_,
      borders_, small_font_, hover_highlight_, mouse_inside_;
  int text_position_;
  float font_placement_{}, margin_width_{}, margin_height_{};
};

}  // namespace beezer_app
