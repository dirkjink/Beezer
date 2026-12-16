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

#include <libbeezer/newgui.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/view.hpp>

namespace beezer_app {

enum BevelThickness {
  bt_inset_thickness = 1,
  bt_outset_thickness = 1,
  bt_bulge_thickness = 2,
  bt_deep_thickness = 2,
  bt_no_bevel_thickness = 0
};

enum BevelType { bt_inset, bt_deep, bt_outset, bt_bulge, bt_no_bevel };

// NewGUI port: draws its edges on NewGUI's canvas; the colors follow the
// parent's background when attached (Haiku's version took it in the
// constructor, before it had a parent). NewGUI keeps what a view drew, so
// frame_resized() needs no partial redraw.
class BevelView : public View {
 public:
  BevelView(gfx::Rect frame, const char* name, BevelType bevel_mode,
            ResizingMode resize_mask = follow_left_top,
            ViewFlags flags = ViewFlag::will_draw);

  // Inherited hooks
  void draw(look::DrawContext& context) override;
  void frame_resized(float new_width, float new_height) override;
  void attached_to_window() override;

  // Additional hooks
  [[nodiscard]] float edge_thickness() const;

 private:
  void set_colors(const gfx::Color& back_color);

  // Private members
  BevelType bevel_type_;
  gfx::Color dark_edge1_{}, dark_edge2_{}, light_edge_{};
  float edge_thickness_{bt_no_bevel_thickness};
};

}  // namespace beezer_app
