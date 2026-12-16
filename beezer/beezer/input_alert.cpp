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

#include <beezer/input_alert.hpp>

#include <beezer/ui_constants.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

namespace {

const std::uint32_t button0 = '_b0_';
const std::uint32_t input_box_modified = '_ip_';

}  // namespace

InputAlert::InputAlert(const char* title, const char* text,
                       const char* initial_text, bool hide_typing,
                       const char* button1, const char* button2,
                       const char* button3, Messenger target,
                       std::unique_ptr<Message> message)
    : Window(
          gfx::Rect{0, 0, 300, 100}, title, WindowLook::modal,
          target.is_valid() ? WindowFeel::modal_subset : WindowFeel::modal_app,
          WindowFlag::not_resizable | WindowFlag::auto_update_size_limits),

      target_(std::move(target)),
      message_(std::move(message)) {
  // Modal to the target's window; to the application when the target is none
  if (!target_.is_valid() || !add_to_subset(target_).has_value()) {
    set_feel(WindowFeel::modal_app);
  }

  auto heading = std::make_unique<widgets::Label>("InputAlert:Title", title);
  heading->set_font(text::Font::bold());

  auto input_box = std::make_unique<widgets::TextField>(
      "InputAlert:Input", text, initial_text != nullptr ? initial_text : "",
      nullptr);
  input_box_ = input_box.get();
  input_box_->set_modification_message(
      std::make_unique<Message>(input_box_modified));
  // hide_typing() empties the text (as Haiku's), so the text comes after it
  input_box_->text_view()->hide_typing(hide_typing);
  input_box_->set_text(initial_text != nullptr ? initial_text : "");

  auto group =
      layout::builder::Group<>(this, layout::Orientation::vertical, ui_margin)
          .add(std::move(heading))
          .add(std::move(input_box));
  auto row = group.add_group(layout::Orientation::horizontal, ui_margin);
  row.add_glue();
  std::int32_t index = 0;
  for (const char* label : {button1, button2, button3}) {
    if (label == nullptr || label[0] == '\0') {
      continue;
    }
    auto button = std::make_unique<widgets::Button>(
        std::string("InputAlert:Button") + std::to_string(index), label,
        std::make_unique<Message>(button0 + static_cast<std::uint32_t>(index)));
    last_button_ = button.get();
    row.add(std::move(button));
    index++;
  }
  row.end().set_insets(2 * ui_margin);

  // Like an alert: the last button is the default, Escape is the first
  if (last_button_ != nullptr) {
    set_default_button(last_button_);
    last_button_->set_enabled(!input_box_->text_view()->text().empty());
  }
  // (a filter as NewGUI's Alert has, shortcuts need a modifier)
  add_common_filter(std::make_unique<MessageFilter>(
      msg_key_down, [this](Message* message, Handler**, MessageFilter*) {
        const std::string_view bytes = message->get_string("bytes", "");
        if (bytes.size() != 1 || bytes[0] != keys::escape) {
          return FilterResult::dispatch;
        }
        (void)post_message(button0);
        return FilterResult::skip;
      }));

  resize_to_preferred();
  center_on_screen();
  input_box_->make_focus(true);
}

void InputAlert::message_received(Message* message) {
  switch (message->what) {
    case button0:
    case button0 + 1:
    case button0 + 2: {
      if (message_ != nullptr && target_.is_valid()) {
        Message answer(*message_);
        (void)answer.add_int32(button_index_field,
                               (std::int32_t)(message->what - button0));
        (void)answer.add_string(input_text_field,
                                input_box_->text_view()->text());
        (void)target_.send_message(answer);
      }
      quit();
      break;
    }

    case input_box_modified: {
      if (last_button_ != nullptr) {
        last_button_->set_enabled(!input_box_->text_view()->text().empty());
      }
      break;
    }

    default:
      Window::message_received(message);
      break;
  }
}

widgets::TextField* InputAlert::text_control() const {
  // Return pointer to our TextField in case caller needs to fiddle with it
  return input_box_;
}

}  // namespace beezer_app
