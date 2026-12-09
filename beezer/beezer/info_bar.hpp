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

#include <List.h>
#include <libbeezer/newgui.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Color.hpp>

namespace beezer_app {

class BarberPole;
class BeezerStringView;

// NewGUI port: draws on NewGUI's canvas; the counts of bytes are 64 bits
// (Haiku's version took 32-bit ones and showed archives over 4 GiB wrongly),
// the height to restore is the bar's own (it was a static shared by all
// windows). The unused list of slot positions is gone.
class InfoBar : public BView {
 public:
  InfoBar(gfx::Rect frame, const char* name, const gfx::Color& back_color);
  ~InfoBar() override;

  // Inherited hooks
  void Draw(DrawContext& context) override;
  void AttachedToWindow() override;
  void MouseDown(gfx::Point point) override;

  // Additional hooks
  virtual void redraw();
  virtual void update_files_display(int32 selected_count, int32 total_count,
                                    bool set_total_count);
  virtual void update_bytes_display(int64 selected_bytes, int64 total_bytes,
                                    bool set_total_bytes);
  virtual void update_by(int32 count_by, int64 bytes_by);
  virtual void toggle();
  [[nodiscard]] virtual bool is_shown() const;
  [[nodiscard]] virtual float height() const;
  [[nodiscard]] BarberPole* load_indicator() const;

  // Static constants
  static constexpr float mk_vert_spacing = 3;
  static constexpr float mk_horiz_spacing = 2;

 protected:
  // Protected members
  void render_edges(gfx::Canvas& canvas);
  void add_separator_item(float wherex, bool final_separator);
  BView* add_separator_view(float x, float top, float bottom_inset,
                            const gfx::Color& color, const char* name);

  BView *final_sep_{nullptr}, *final_sep_edge_{nullptr};
  BeezerStringView *files_str_{nullptr}, *bytes_str_{nullptr};
  BarberPole* barber_pole_{nullptr};
  bool is_hidden_{false};
  int32 horiz_gap_, vert_gap_, files_total_{0L}, selected_files_{0L};
  float final_x_{0}, un_hidden_height_;
  BList separator_list_;
  int64 total_bytes_{0}, selected_bytes_{0};
  gfx::Color back_color_, light_edge_{}, dark_edge1_{}, dark_edge2_{},
      dark_edge3_{};
};

}  // namespace beezer_app
