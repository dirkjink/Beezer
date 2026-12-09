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

#include <libbeezer/newgui.hpp>
#include <libngui/TextView.hpp>

namespace beezer_app {

inline constexpr gfx::Rect internal_text_rect{
    .x0 = 2, .y0 = 2, .x1 = 6000, .y1 = 0};

// NewGUI port: the context menu belongs to the main menu, the log only shows it
// (asynchronous, as NewGUI's pop-up menus are; the chosen item's message goes
// to the window).
class LogTextView : public BTextView {
 public:
  LogTextView(gfx::Rect frame, const char* name, BResizingMode resize_mask,
              BViewFlags flags = BViewFlag::WillDraw);

  // Inherited hooks
  void MakeFocus(bool focused = true) override;
  void MouseDown(gfx::Point point) override;

  // Additional hooks
  using BTextView::Copy;
  void Copy();
  void set_context_menu(BPopUpMenu* context_menu);
  void add_text(const char* text, bool new_line = true,
                bool capitalize_first_letter = false,
                bool trim_leading_spaces = true);

 private:
  // Private hooks
  void init_self();

  // Private members
  BPopUpMenu* context_menu_{};
};

}  // namespace beezer_app
