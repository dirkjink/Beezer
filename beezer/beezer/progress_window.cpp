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
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/status_bar.hpp>
#include <libngui/window.hpp>

#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

ProgressWindow::ProgressWindow(const Messenger& caller_window,
                               Message* action_message, volatile bool*& cancel)
    : Window(
          gfx::Rect{0, 0, 371, 1}, "", WindowLook::modal,
          caller_window.is_valid() ? WindowFeel::modal_subset
                                   : WindowFeel::normal,
          // NewGUI has no B_NOT_V_RESIZABLE; the layout keeps the height fixed
          WindowFlag::not_zoomable | WindowFlag::not_closable |
              WindowFlag::auto_update_size_limits) {
  if (caller_window.is_valid()) {
    (void)add_to_subset(caller_window);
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
  const int32 file_count = action_message->get_int32(count_field, 0);
  const std::string action(
      action_message->get_string(progress_action_field, ""));
  const std::string prepare_string(
      action_message->get_string(preparing_field, ""));

  auto icon_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{0, 0, 32, 32}, "ProgressWindow:iconView",
      icon_name != nullptr ? BitmapPool::load_app_vector(icon_name, 32, 32)
                           : nullptr);
  icon_view->set_explicit_min_size({32, 32});
  icon_view->set_explicit_max_size({32, 32});
  auto str_view = std::make_unique<HeadingView>(
      "ProgressWindow:StringView", action.c_str(), startup_main_heading);

  auto status_bar =
      std::make_unique<widgets::StatusBar>("ProgressWindow:StatusBar");
  status_bar_ = status_bar.get();
  status_bar_->set_text(prepare_string);
  status_bar_->set_bar_height(progressbar_height);
  status_bar_->set_bar_color(progress_color);
  status_bar_->set_max_value(static_cast<float>(file_count));
  file_count_ = file_count;

  auto cancel_button = std::make_unique<widgets::Button>(
      "ProgressWindow:CancelButton", str(s_stop_operation),
      std::make_unique<Message>(msg_stop_operation));
  cancel_button_ = cancel_button.get();

  // FIXME? this doesn't show up unless the SetValue call is changed below
  // leaving it as is for now
  auto barber_pole = std::make_unique<BarberPole>(gfx::Rect{0, 0, 2, 2},
                                                  "ProgressWindow::BarberPole");
  barber_pole_ = barber_pole.get();

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(icon_view), 0)
      .add_group(layout::Orientation::vertical, 0)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(str_view), 0)
      .add_glue()
      .end()
      .add_group(layout::Orientation::horizontal)
      .add(std::move(barber_pole), 0)
      .add(std::move(status_bar))
      .end()
      .end()
      .end()
      .add_group(layout::Orientation::horizontal)
      .add_glue()
      .add(std::move(cancel_button), 0)
      .end()
      .set_insets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  // Center window on-screen & set the constraints
  resize_to_preferred();
  if (frame().width() < 371) {
    resize_to(371, frame().height());
  }
  center_on_screen();

  cancel = &cancel_;
  barber_pole_->set_value(false, false);
  set_pulse_rate(barber_pole_pulse_rate);
}

void ProgressWindow::message_received(Message* message) {
  switch (message->what) {
    case bzr_update_progress: {
      BString file_count_update_str;
      file_count_update_str << progress_count_++ << " of " << file_count_;
      status_bar_->update(1.0F, message->get_string("text", ""),
                          file_count_update_str.String());
      (void)message->send_reply(Message('repl'));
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
        const float current_value = status_bar_->current_value();
        const float max_value = status_bar_->max_value();
        if (current_value < max_value) {
          status_bar_->update(max_value - current_value);
        }

        snooze(65000);
      }

      // Added minor time delay so that window doesn't close before progress bar
      // updates
      snooze(90000);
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
