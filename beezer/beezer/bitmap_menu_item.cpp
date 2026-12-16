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

#include <beezer/bitmap_menu_item.hpp>

#include <beezer/bitmap_pool.hpp>

#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

BitmapMenuItem::BitmapMenuItem(std::unique_ptr<widgets::Menu> sub_menu,
                               SharedBitmap bitmap)
    : widgets::MenuItem(std::move(sub_menu)), bitmap_(std::move(bitmap)) {}

void BitmapMenuItem::draw_content(look::DrawContext& context) {
  if (!bitmap_) {
    return;
  }

  const gfx::Rect pixels = bitmap_->bounds();
  const gfx::Point where = content_location();
  context.canvas.draw_image(
      bitmap_->image(), {0, 0, pixels.width(), pixels.height()},
      {where.x, where.y, where.x + pixels.width(), where.y + pixels.height()});
}

void BitmapMenuItem::get_content_size(float* width, float* height) {
  // NewGUI asks for one of them alone at times (the other is nullptr)
  if (width != nullptr) {
    *width = bitmap_ ? bitmap_->bounds().width() : 16;
  }
  if (height != nullptr) {
    *height = bitmap_ ? bitmap_->bounds().height() : 16;
  }
}

}  // namespace beezer_app
