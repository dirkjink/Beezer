/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2012, Chris Roberts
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

#include <beezer/static_bitmap_view.hpp>

#include <beezer/bitmap_pool.hpp>

#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/view.hpp>

#include <utility>

namespace beezer_app {

StaticBitmapView::StaticBitmapView(gfx::Rect frame, const char* name,
                                   SharedBitmap bmp, ResizingMode resize_mask,
                                   ViewFlags flags)
    : View(frame, name, resize_mask, flags | ViewFlag::will_draw),
      bitmap_(std::move(bmp)) {
  set_view_color(look::ColorRole::panel_background);
}

void StaticBitmapView::draw(look::DrawContext& context) {
  if (!bitmap_) {
    return;
  }

  const gfx::Rect pixels = bitmap_->bounds();
  context.canvas.draw_image(bitmap_->image(),
                            {0, 0, pixels.width(), pixels.height()},
                            {0, 0, pixels.width(), pixels.height()});
}

void StaticBitmapView::get_preferred_size(float* width, float* height) {
  *width = bitmap_ ? bitmap_->bounds().width() : 0;
  *height = bitmap_ ? bitmap_->bounds().height() : 0;
}

}  // namespace beezer_app
