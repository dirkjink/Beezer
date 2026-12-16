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

#include <beezer/status_window.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/barber_pole.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/startup_window.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <OS.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/window.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

StatusWindow::StatusWindow(const char* title, const Messenger& caller_window,
                           const char* text, volatile bool* cancel)
    : Window(gfx::Rect{0, 0, 301, 1}, title, WindowLook::modal,
             caller_window.is_valid() ? WindowFeel::modal_subset
                                      : WindowFeel::normal,
             WindowFlag::not_resizable | WindowFlag::not_zoomable |
                 WindowFlag::not_closable |
                 WindowFlag::auto_update_size_limits) {
  if (caller_window.is_valid()) {
    (void)add_to_subset(caller_window);
  }

  const SharedBitmap icon =
      BitmapPool::load_app_vector("Img:WarnAlert", 32, 32);
  auto icon_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{0, 0, 32, 32}, "StatusWindow:iconView", icon);
  icon_view->set_explicit_min_size({32, 32});
  icon_view->set_explicit_max_size({32, 32});
  auto title_str_view = std::make_unique<HeadingView>(
      "StatusWindow:StringView", title, startup_main_heading);
  auto barber_pole = std::make_unique<BarberPole>(gfx::Rect{0, 0, 2, 2},
                                                  "StatusWindow::BarberPole");
  barber_pole_ = barber_pole.get();
  float pole_width = 0.0F;
  float pole_height = 0.0F;
  barber_pole_->get_preferred_size(&pole_width, &pole_height);
  barber_pole_->set_explicit_min_size({pole_width, 16});
  barber_pole_->set_explicit_max_size({pole_width, 16});
  auto text_label =
      std::make_unique<widgets::Label>("StatusWindow:StringView", text);

  layout::builder::Group<> layout(this, layout::Orientation::vertical);
  layout.add_group(layout::Orientation::horizontal)
      .add(std::move(icon_view), 0)
      .add_group(layout::Orientation::vertical, 0)
      .add(std::move(title_str_view))
      .add_group(layout::Orientation::horizontal)
      .add(std::move(barber_pole), 0)
      .add(std::move(text_label))
      .add_glue()
      .end()
      .end()
      .add_glue()
      .end()
      .set_insets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  if (cancel != nullptr) {
    layout.add_group(layout::Orientation::horizontal, 0)
        .add_glue()
        .add(std::make_unique<widgets::Button>(
            "StatusWindow:CancelButton", str(s_stop_operation),
            std::make_unique<Message>(msg_stop_operation)))
        .add_glue()
        .end();
  }

  // Center our window on screen
  resize_to_preferred();
  center_on_screen();

  set_pulse_rate(barber_pole_pulse_rate);
  barber_pole_->set_value(true, false);
  if (cancel != nullptr) {
    *cancel = false;
  }

  cancel_ = cancel;
}

void StatusWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_stop_operation: {
      barber_pole_->set_value(false, false);
      if (cancel_ != nullptr) {
        *cancel_ = true;
      }

      break;
    }

    case msg_close: {
      snooze(70000);
      barber_pole_->set_value(false, false);
      quit();
      break;
    }

    default: {
      Window::message_received(message);
      break;
    }
  }
}

}  // namespace beezer_app
