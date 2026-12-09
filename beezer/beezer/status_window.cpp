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
#include <libngui/Button.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StringView.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <chrono>
#include <memory>
#include <utility>

namespace beezer_app {

StatusWindow::StatusWindow(const char* title, const BMessenger& caller_window,
                           const char* text, volatile bool* cancel)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 301, .y1 = 1}, title,
              BWindowLook::Modal,
              caller_window.IsValid() ? BWindowFeel::ModalSubset
                                      : BWindowFeel::Normal,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable |
                  BWindowFlag::NotClosable |
                  BWindowFlag::AutoUpdateSizeLimits) {
  if (caller_window.IsValid()) {
    (void)AddToSubset(caller_window);
  }

  const SharedBitmap icon =
      BitmapPool::load_app_vector("Img:WarnAlert", 32, 32);
  auto icon_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 32, .y1 = 32}, "StatusWindow:iconView",
      icon);
  icon_view->SetExplicitMinSize({.w = 32, .h = 32});
  icon_view->SetExplicitMaxSize({.w = 32, .h = 32});
  auto title_str_view = std::make_unique<HeadingView>(
      "StatusWindow:StringView", title, startup_main_heading);
  auto barber_pole = std::make_unique<BarberPole>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 2, .y1 = 2},
      "StatusWindow::BarberPole");
  barber_pole_ = barber_pole.get();
  float pole_width = 0.0F;
  float pole_height = 0.0F;
  barber_pole_->GetPreferredSize(&pole_width, &pole_height);
  barber_pole_->SetExplicitMinSize({.w = pole_width, .h = 16});
  barber_pole_->SetExplicitMaxSize({.w = pole_width, .h = 16});
  auto text_label =
      std::make_unique<BStringView>("StatusWindow:StringView", text);

  BLayoutBuilder::Group<> layout(this, BOrientation::Vertical);
  layout.AddGroup(BOrientation::Horizontal)
      .Add(std::move(icon_view), 0)
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(title_str_view))
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(barber_pole), 0)
      .Add(std::move(text_label))
      .AddGlue()
      .End()
      .End()
      .AddGlue()
      .End()
      .SetInsets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  if (cancel != nullptr) {
    layout.AddGroup(BOrientation::Horizontal, 0)
        .AddGlue()
        .Add(std::make_unique<BButton>(
            "StatusWindow:CancelButton", str(s_stop_operation),
            std::make_unique<BMessage>(msg_stop_operation)))
        .AddGlue()
        .End();
  }

  // Center our window on screen
  ResizeToPreferred();
  CenterOnScreen();

  SetPulseRate(std::chrono::microseconds(K_BARBERPOLE_PULSERATE));
  barber_pole_->set_value(true, false);
  if (cancel != nullptr) {
    *cancel = false;
  }

  cancel_ = cancel;
}

void StatusWindow::MessageReceived(BMessage* message) {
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
      Quit();
      break;
    }

    default: {
      BWindow::MessageReceived(message);
      break;
    }
  }
}

}  // namespace beezer_app
