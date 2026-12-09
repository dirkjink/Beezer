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

#include <libngui/ControlLook.hpp>
#include <libngui/Palette.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Rect.hpp>

#include <utility>

namespace beezer_app {

StaticBitmapView::StaticBitmapView(gfx::Rect frame, const char* name,
                                   SharedBitmap bmp, BResizingMode resize_mask,
                                   BViewFlags flags)
    : BView(frame, name, resize_mask, flags | BViewFlag::WillDraw),
      bitmap_(std::move(bmp)) {
  SetViewUIColor(BColorWhich::PanelBackground);
}

StaticBitmapView::~StaticBitmapView() = default;

void StaticBitmapView::Draw(DrawContext& context) {
  if (!bitmap_) {
    return;
  }

  const gfx::Rect pixels = bitmap_->Bounds();
  context.canvas.DrawImage(
      bitmap_->Image(),
      {.x0 = 0, .y0 = 0, .x1 = pixels.Width(), .y1 = pixels.Height()},
      {.x0 = 0, .y0 = 0, .x1 = pixels.Width(), .y1 = pixels.Height()});
}

void StaticBitmapView::GetPreferredSize(float* width, float* height) {
  *width = bitmap_ ? bitmap_->Bounds().Width() : 0;
  *height = bitmap_ ? bitmap_->Bounds().Height() : 0;
}

}  // namespace beezer_app
