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

#include <libngui/clock.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/view.hpp>
#include <libngui/window.hpp>

#include <chrono>

namespace beezer_app {

BarberPole::BarberPole(gfx::Rect frame, const char* name)
    : BevelView(frame, name, bt_inset, follow_left_top,
                ViewFlag::will_draw | ViewFlag::pulse_needed),
      pole_image_(load_png(image_directory() / "BarberPole.png")) {
  if (pole_image_) {
    image_width_ = pole_image_->bounds().width();
    image_height_ = pole_image_->bounds().height();
  }
  edge_thickness_ = edge_thickness();
  y_ = edge_thickness_;
  animate_ = false;
  hide();
}

void BarberPole::draw(look::DrawContext& context) {
  // The stripes move up: the image is drawn m_y pixels higher each time
  if (pole_image_) {
    const gfx::Rect view_bounds = bounds();
    context.canvas.save();
    context.canvas.clip_rect({edge_thickness_, edge_thickness_,
                              view_bounds.x1 - edge_thickness_,
                              view_bounds.y1 - edge_thickness_});
    context.canvas.draw_image(
        pole_image_->image(), {0, 0, image_width_, image_height_},
        {edge_thickness_, -y_, edge_thickness_ + image_width_,
         image_height_ - y_});
    context.canvas.restore();
  }

  BevelView::draw(context);
}

void BarberPole::pulse() { animate(); }

void BarberPole::get_preferred_size(float* width, float* height) {
  // Auto size the control (according to the bitmap we got)
  // The height is caller controllable - if zero we resize to half of bitmap
  // height
  *width = image_width_ + 2 * edge_thickness_;
  if (bounds().height() == 0) {
    *height = (image_height_ / 2.0F) + edge_thickness_;
  } else {
    *height = bounds().height();
  }
}

float BarberPole::width() const { return image_width_ + (2 * edge_thickness_); }

void BarberPole::attached_to_window() {
  resize_to_preferred();
  BevelView::attached_to_window();
}

void BarberPole::set_value(bool animate, bool adjust_pulse) {
  animate_ = animate;
  if (animate_) {
    if (adjust_pulse && window() != nullptr) {
      window()->set_pulse_rate(window()->pulse_rate() > Clock::Time::zero()
                                   ? window()->pulse_rate()
                                   : barber_pole_pulse_rate);
    }

    show();
  } else {
    if (adjust_pulse && window() != nullptr) {
      window()->set_pulse_rate(Clock::Time::zero());
    }

    hide();
  }
}

bool BarberPole::is_animating() const { return animate_; }

void BarberPole::animate() {
  if (y_ <= bounds().y1 - 1 - 2 * edge_thickness_) {
    y_++;
  } else {
    y_ = edge_thickness_ + 1;
  }

  if (animate_) {
    invalidate();
  }
}

}  // namespace beezer_app
