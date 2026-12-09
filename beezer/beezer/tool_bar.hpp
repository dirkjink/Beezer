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

#include <beezer/namespaces.hpp>

#include <List.h>
#include <libbeezer/newgui.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Color.hpp>

#include <memory>

namespace beezer_app {

class ImageButton;

// NewGUI port: draws on NewGUI's canvas; buttons and separators are child views
// at fixed frames as before, AddItem() takes the button's ownership.
class ToolBar : public BView {
 public:
  ToolBar(gfx::Rect frame, const char* name, const gfx::Color& back_color);
  ~ToolBar() override;

  // Inherited hooks
  void AttachedToWindow() override;
  void Draw(DrawContext& context) override;
  void MouseDown(gfx::Point point) override;

  // Additional hooks
  virtual void redraw();
  virtual ImageButton* add_item(std::unique_ptr<ImageButton> button);
  virtual float add_separator_item(bool final_separator = false);
  virtual gfx::Rect inner_frame();
  virtual void toggle();
  [[nodiscard]] virtual bool is_shown() const;
  [[nodiscard]] virtual bool is_enabled() const;
  virtual void set_enabled(bool enable);
  [[nodiscard]] virtual float height() const;

  // Static constants
  static constexpr float mk_vert_spacing = 3;
  static constexpr float mk_horiz_spacing = 2;
  static constexpr float mk_border = 2;

 protected:
  // Protected members
  virtual void render_edges(gfx::Canvas& canvas);
  BView* add_separator_view(float x, float top, float bottom_inset,
                            const gfx::Color& color, const char* name);

  // Protected members
  BView *final_sep_{nullptr}, *final_sep_edge_{nullptr};
  bool is_enabled_{true};
  bool is_hidden_{false};
  gfx::Point pt_to_draw_;
  int32 n_buttons_{0}, n_separators_{0L}, horiz_gap_, vert_gap_;
  float un_hidden_height_;
  BList button_list_, separator_list_;
  gfx::Color back_color_, light_edge_{}, dark_edge1_{}, dark_edge2_{},
      dark_edge3_{};
  using Inherited = BView;
};

}  // namespace beezer_app
