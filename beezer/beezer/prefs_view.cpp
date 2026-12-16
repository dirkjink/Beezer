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

#include <beezer/prefs_view.hpp>

#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/ui_constants.hpp>

#include <libngui/gfx/rect.hpp>
#include <libngui/message.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

PrefsView::PrefsView(gfx::Rect frame, const char* title,
                     const char* description)
    : BevelView(frame, "", bt_inset, follow_left_top, ViewFlag::will_draw),
      // For use in inherited classes - to provide consistency among them we
      // give these member functions which they are supposed to use when needed
      margin_(ui_margin + 2),

      title_str_(title),
      description_str_(description) {
  set_view_color(background_color);
  section_font_ = text::Font::bold();
}

const char* PrefsView::description() const { return description_str_.String(); }

const char* PrefsView::title() const { return title_str_.String(); }

bool PrefsView::is_checked(widgets::CheckBox* chk_box) const {
  // Convert checkbox's value as a bool
  return chk_box->value() == widgets::control_on;
}

void PrefsView::add_revert_button() {
  const gfx::Rect view_bounds = bounds();
  revert_btn_ = add(std::make_unique<widgets::Button>(
      gfx::Rect{view_bounds.x1 - margin_ - button_width,
                view_bounds.y1 - margin_ - button_height - 1,
                view_bounds.x1 - margin_, view_bounds.y1 - margin_ - 1},
      "PrefsView:defaultBtn", str(s_revert),
      std::make_unique<Message>(msg_revert), follow_left_top,
      ViewFlag::will_draw | ViewFlag::navigable));
}

void PrefsView::set_bitmap(SharedBitmap bmp) { bitmap_ = std::move(bmp); }

SharedBitmap PrefsView::bitmap() const { return bitmap_; }

void PrefsView::render() {
  // Derived class will override this, deliberately not made abstract
}

void PrefsView::save() {
  // Derived class will override this, deliberately not made abstract
}

void PrefsView::load() {
  // Derived class will override this, deliberately not made abstract
}

}  // namespace beezer_app
