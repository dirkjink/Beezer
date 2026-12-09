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

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StringView.hpp>
#include <libngui/SupportDefs.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <memory>
#include <string>
#include <utility>

namespace beezer_app {

namespace {

const uint32 button0 = '_b0_';
const uint32 input_box_modified = '_ip_';

}  // namespace

InputAlert::InputAlert(const char* title, const char* text,
                       const char* initial_text, bool hide_typing,
                       const char* button1, const char* button2,
                       const char* button3, BMessenger target,
                       std::unique_ptr<BMessage> message)
    : BWindow(
          gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 300, .y1 = 100}, title,
          BWindowLook::Modal,
          target.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::ModalApp,
          BWindowFlag::NotResizable | BWindowFlag::AutoUpdateSizeLimits),

      target_(std::move(target)),
      message_(std::move(message)) {
  // Modal to the target's window; to the application when the target is none
  if (!target_.IsValid() || !AddToSubset(target_).has_value()) {
    SetFeel(BWindowFeel::ModalApp);
  }

  auto heading = std::make_unique<BStringView>("InputAlert:Title", title);
  heading->SetFont(BFont::Bold());

  auto input_box = std::make_unique<BTextControl>(
      "InputAlert:Input", text, initial_text != nullptr ? initial_text : "",
      nullptr);
  input_box_ = input_box.get();
  input_box_->SetModificationMessage(
      std::make_unique<BMessage>(input_box_modified));
  // HideTyping() empties the text (as Haiku's), so the text comes after it
  input_box_->TextView()->HideTyping(hide_typing);
  input_box_->SetText(initial_text != nullptr ? initial_text : "");

  auto group = BLayoutBuilder::Group<>(this, BOrientation::Vertical, ui_margin)
                   .Add(std::move(heading))
                   .Add(std::move(input_box));
  auto row = group.AddGroup(BOrientation::Horizontal, ui_margin);
  row.AddGlue();
  int32 index = 0;
  for (const char* label : {button1, button2, button3}) {
    if (label == nullptr || label[0] == '\0') {
      continue;
    }
    auto button = std::make_unique<BButton>(
        std::string("InputAlert:Button") + std::to_string(index), label,
        std::make_unique<BMessage>(button0 + static_cast<uint32>(index)));
    last_button_ = button.get();
    row.Add(std::move(button));
    index++;
  }
  row.End().SetInsets(2 * ui_margin);

  // Like an alert: the last button is the default, Escape is the first
  if (last_button_ != nullptr) {
    SetDefaultButton(last_button_);
    last_button_->SetEnabled(!input_box_->TextView()->Text().empty());
  }
  // (a filter as NewGUI's BAlert has, shortcuts need a modifier)
  AddCommonFilter(std::make_unique<BMessageFilter>(
      kKeyDown, [this](BMessage* message, BHandler**, BMessageFilter*) {
        std::string_view const bytes = message->GetString("bytes", "");
        if (bytes.size() != 1 || bytes[0] != keys::kEscape) {
          return BFilterResult::Dispatch;
        }
        (void)PostMessage(button0);
        return BFilterResult::Skip;
      }));

  ResizeToPreferred();
  CenterOnScreen();
  input_box_->MakeFocus(true);
}

void InputAlert::MessageReceived(BMessage* message) {
  switch (message->what) {
    case button0:
    case button0 + 1:
    case button0 + 2: {
      if (message_ != nullptr && target_.IsValid()) {
        BMessage answer(*message_);
        (void)answer.AddInt32(button_index_field,
                              (int32)(message->what - button0));
        (void)answer.AddString(input_text_field,
                               input_box_->TextView()->Text());
        (void)target_.SendMessage(answer);
      }
      Quit();
      break;
    }

    case input_box_modified: {
      if (last_button_ != nullptr) {
        last_button_->SetEnabled(!input_box_->TextView()->Text().empty());
      }
      break;
    }

    default:
      BWindow::MessageReceived(message);
      break;
  }
}

BTextControl* InputAlert::text_control() const {
  // Return pointer to our BTextControl in case caller needs to fiddle with it
  return input_box_;
}

}  // namespace beezer_app
