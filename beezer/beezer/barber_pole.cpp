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

#include <beezer/barber_pole.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/bevel_view.hpp>
#include <beezer/image_loader.hpp>

#include <libngui/Clock.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <chrono>

namespace beezer_app {

BarberPole::BarberPole(gfx::Rect frame, const char* name)
    : BevelView(frame, name, bt_inset, kFollowLeftTop,
                BViewFlag::WillDraw | BViewFlag::PulseNeeded),
      pole_image_(load_png(image_directory() / "BarberPole.png")) {
  if (pole_image_) {
    image_width_ = pole_image_->Bounds().Width();
    image_height_ = pole_image_->Bounds().Height();
  }
  edge_thickness_ = edge_thickness();
  y_ = edge_thickness_;
  animate_ = false;
  Hide();
}

void BarberPole::Draw(DrawContext& context) {
  // The stripes move up: the image is drawn m_y pixels higher each time
  if (pole_image_) {
    const gfx::Rect bounds = Bounds();
    context.canvas.Save();
    context.canvas.ClipRect({.x0 = edge_thickness_,
                             .y0 = edge_thickness_,
                             .x1 = bounds.x1 - edge_thickness_,
                             .y1 = bounds.y1 - edge_thickness_});
    context.canvas.DrawImage(
        pole_image_->Image(),
        {.x0 = 0, .y0 = 0, .x1 = image_width_, .y1 = image_height_},
        {.x0 = edge_thickness_,
         .y0 = -y_,
         .x1 = edge_thickness_ + image_width_,
         .y1 = image_height_ - y_});
    context.canvas.Restore();
  }

  BevelView::Draw(context);
}

void BarberPole::Pulse() { animate(); }

void BarberPole::GetPreferredSize(float* width, float* height) {
  // Auto size the control (according to the bitmap we got)
  // The height is caller controllable - if zero we resize to half of bitmap
  // height
  *width = image_width_ + 2 * edge_thickness_;
  if (Bounds().Height() == 0) {
    *height = (image_height_ / 2.0F) + edge_thickness_;
  } else {
    *height = Bounds().Height();
  }
}

float BarberPole::width() const { return image_width_ + (2 * edge_thickness_); }

void BarberPole::AttachedToWindow() {
  ResizeToPreferred();
  BevelView::AttachedToWindow();
}

void BarberPole::set_value(bool animate, bool adjust_pulse) {
  animate_ = animate;
  if (animate_) {
    if (adjust_pulse && Window() != nullptr) {
      Window()->SetPulseRate(Window()->PulseRate() > Clock::Time::zero()
                                 ? Window()->PulseRate()
                                 : barber_pole_pulse_rate);
    }

    Show();
  } else {
    if (adjust_pulse && Window() != nullptr) {
      Window()->SetPulseRate(Clock::Time::zero());
    }

    Hide();
  }
}

bool BarberPole::is_animating() const { return animate_; }

void BarberPole::animate() {
  if (y_ <= Bounds().y1 - 1 - 2 * edge_thickness_) {
    y_++;
  } else {
    y_ = edge_thickness_ + 1;
  }

  if (animate_) {
    Invalidate();
  }
}

}  // namespace beezer_app
