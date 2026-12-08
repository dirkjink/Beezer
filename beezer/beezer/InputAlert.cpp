/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>

#include <beezer/InputAlert.hpp>
#include <beezer/UIConstants.hpp>



namespace {


const uint32 kButton0 = '_b0_';
const uint32 kInputBox = '_ip_';


} // namespace



InputAlert::InputAlert(const char* title, const char* text, const char* initialText, bool hideTyping,
                       const char* button1, const char* button2, const char* button3,
                       BMessenger target, std::unique_ptr<BMessage> message)
    : BWindow(gfx::Rect{0, 0, 300, 100}, title, BWindowLook::Modal,
              target.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::ModalApp,
              BWindowFlag::NotResizable | BWindowFlag::AutoUpdateSizeLimits),
      m_lastButton(NULL),
      m_target(std::move(target)),
      m_message(std::move(message))
{
    // Modal to the target's window; to the application when the target is none
    if (m_target.IsValid() == false || AddToSubset(m_target).has_value() == false)
        SetFeel(BWindowFeel::ModalApp);

    auto heading = std::make_unique<BStringView>("InputAlert:Title", title);
    heading->SetFont(BFont::Bold());

    auto inputBox = std::make_unique<BTextControl>("InputAlert:Input", text, initialText != NULL ? initialText : "",
                                                   nullptr);
    m_inputBox = inputBox.get();
    m_inputBox->SetModificationMessage(std::make_unique<BMessage>(kInputBox));
    // HideTyping() empties the text (as Haiku's), so the text comes after it
    m_inputBox->TextView()->HideTyping(hideTyping);
    m_inputBox->SetText(initialText != NULL ? initialText : "");

    auto group = BLayoutBuilder::Group<>(this, BOrientation::Vertical, K_MARGIN)
        .Add(std::move(heading))
        .Add(std::move(inputBox));
    auto row = group.AddGroup(BOrientation::Horizontal, K_MARGIN);
    row.AddGlue();
    int32 index = 0;
    for (const char* label : {button1, button2, button3})
    {
        if (label == NULL || label[0] == '\0')
            continue;
        auto button = std::make_unique<BButton>(std::string("InputAlert:Button") + std::to_string(index), label,
                                                std::make_unique<BMessage>(kButton0 + index));
        m_lastButton = button.get();
        row.Add(std::move(button));
        index++;
    }
    row.End().SetInsets(2 * K_MARGIN);

    // Like an alert: the last button is the default, Escape is the first
    if (m_lastButton != NULL)
    {
        SetDefaultButton(m_lastButton);
        m_lastButton->SetEnabled(m_inputBox->TextView()->Text().empty() == false);
    }
    // (a filter as NewGUI's BAlert has, shortcuts need a modifier)
    AddCommonFilter(std::make_unique<BMessageFilter>(kKeyDown,
        [this](BMessage* message, BHandler**, BMessageFilter*)
        {
            std::string_view bytes = message->GetString("bytes", "");
            if (bytes.size() != 1 || bytes[0] != keys::kEscape)
                return BFilterResult::Dispatch;
            (void)PostMessage(kButton0);
            return BFilterResult::Skip;
        }));

    ResizeToPreferred();
    CenterOnScreen();
    m_inputBox->MakeFocus(true);
}



void InputAlert::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case kButton0: case kButton0 + 1: case kButton0 + 2:
        {
            if (m_message != NULL && m_target.IsValid())
            {
                BMessage answer(*m_message);
                (void)answer.AddInt32(kButtonIndex, (int32)(message->what - kButton0));
                (void)answer.AddString(kInputText, m_inputBox->TextView()->Text());
                (void)m_target.SendMessage(answer);
            }
            Quit();
            break;
        }

        case kInputBox:
        {
            if (m_lastButton != NULL)
                m_lastButton->SetEnabled(m_inputBox->TextView()->Text().empty() == false);
            break;
        }

        default:
            BWindow::MessageReceived(message);
            break;
    }
}



BTextControl* InputAlert::TextControl() const
{
    // Return pointer to our BTextControl in case caller needs to fiddle with it
    return m_inputBox;
}
