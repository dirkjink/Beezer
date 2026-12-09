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

#include <beezer/progress_window.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/barber_pole.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/startup_window.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <OS.h>
#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/Button.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

ProgressWindow::ProgressWindow(const BMessenger& caller_window,
                               BMessage* action_message, volatile bool*& cancel)
    : BWindow(
          gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 371, .y1 = 1}, "",
          BWindowLook::Modal,
          caller_window.IsValid() ? BWindowFeel::ModalSubset
                                  : BWindowFeel::Normal,
          // NewGUI has no B_NOT_V_RESIZABLE; the layout keeps the height fixed
          BWindowFlag::NotZoomable | BWindowFlag::NotClosable |
              BWindowFlag::AutoUpdateSizeLimits) {
  if (caller_window.IsValid()) {
    (void)AddToSubset(caller_window);
  }

  const char* icon_name = nullptr;
  switch (action_message->what) {
    case msg_extract_to:
    case msg_extract_selected_to:
      icon_name = "Img:ExtractStatus";
      break;

    case msg_actions_delete:
      icon_name = "Img:DeleteStatus";
      break;

    case msg_actions_test:
      icon_name = "Img:TestStatus";
      break;

    case msg_actions_add:
      icon_name = "Img:AddStatus";
      break;
    default:
      break;
  }
  const int32 file_count = action_message->GetInt32(count_field, 0);
  const std::string action(
      action_message->GetString(progress_action_field, ""));
  const std::string prepare_string(
      action_message->GetString(preparing_field, ""));

  auto icon_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 32, .y1 = 32},
      "ProgressWindow:iconView",
      icon_name != nullptr ? BitmapPool::load_app_vector(icon_name, 32, 32)
                           : nullptr);
  icon_view->SetExplicitMinSize({.w = 32, .h = 32});
  icon_view->SetExplicitMaxSize({.w = 32, .h = 32});
  auto str_view = std::make_unique<HeadingView>(
      "ProgressWindow:StringView", action.c_str(), startup_main_heading);

  auto status_bar = std::make_unique<BStatusBar>("ProgressWindow:StatusBar");
  status_bar_ = status_bar.get();
  status_bar_->SetText(prepare_string);
  status_bar_->SetBarHeight(progressbar_height);
  status_bar_->SetBarColor(progress_color);
  status_bar_->SetMaxValue(static_cast<float>(file_count));
  file_count_ = file_count;

  auto cancel_button = std::make_unique<BButton>(
      "ProgressWindow:CancelButton", str(s_stop_operation),
      std::make_unique<BMessage>(msg_stop_operation));
  cancel_button_ = cancel_button.get();

  // FIXME? this doesn't show up unless the SetValue call is changed below
  // leaving it as is for now
  auto barber_pole = std::make_unique<BarberPole>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 2, .y1 = 2},
      "ProgressWindow::BarberPole");
  barber_pole_ = barber_pole.get();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(icon_view), 0)
      .AddGroup(BOrientation::Vertical, 0)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(str_view), 0)
      .AddGlue()
      .End()
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(barber_pole), 0)
      .Add(std::move(status_bar))
      .End()
      .End()
      .End()
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .Add(std::move(cancel_button), 0)
      .End()
      .SetInsets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  // Center window on-screen & set the constraints
  ResizeToPreferred();
  if (Frame().Width() < 371) {
    ResizeTo(371, Frame().Height());
  }
  CenterOnScreen();

  cancel = &cancel_;
  barber_pole_->set_value(false, false);
  SetPulseRate(std::chrono::microseconds(K_BARBERPOLE_PULSERATE));
}

ProgressWindow::~ProgressWindow() = default;

void ProgressWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case BZR_UPDATE_PROGRESS: {
      BString file_count_update_str;
      file_count_update_str << progress_count_++ << " of " << file_count_;
      status_bar_->Update(1.0F, message->GetString("text", ""),
                          file_count_update_str.String());
      (void)message->SendReply(BMessage('repl'));
      break;
    }

    case msg_stop_operation: {
      barber_pole_->set_value(false, false);
      cancel_ = true;
      break;
    }

    case msg_close: {
      // The below fills the status bar fully - for example, gzip tests only 1
      // file even in a tar.gzip (which has many files) thus the status won't
      // fill fully hence, we do this for it - but maybe we shouldn't be doing
      // it ... don't know Hmm, we don't do it for canceled operations
      if (!cancel_) {
        float const current_value = status_bar_->CurrentValue();
        float const max_value = status_bar_->MaxValue();
        if (current_value < max_value) {
          status_bar_->Update(max_value - current_value);
        }

        snooze(65000);
      }

      // Added minor time delay so that window doesn't close before progress bar
      // updates
      snooze(90000);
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
