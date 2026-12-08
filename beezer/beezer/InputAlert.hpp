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

#ifndef _INPUT_ALERT_H
#define _INPUT_ALERT_H

#include <libngui/Messenger.hpp>
#include <libngui/Window.hpp>

#include <memory>

#include <libbeezer/NewGUI.hpp>

#define kInputText        "input_field"
#define kButtonIndex      "button_index"

// NewGUI port: an alert that asks for a line of text. Haiku's version was a BAlert with a text
// control added, whose GetInput() waited for the answer; NewGUI's alerts do not wait, so this is a
// window of its own that sends \a message to \a target with the button pressed (kButtonIndex, 0 for
// the first) and the text (kInputText). The last button needs some text. Modal to \a target's
// window when it is one; the caller shows it and hands it to BLooper::Run().
class InputAlert : public BWindow
{
    public:
        InputAlert(const char* title, const char* text, const char* initialText, bool hideTyping,
                   const char* button1, const char* button2, const char* button3,
                   BMessenger target, std::unique_ptr<BMessage> message);

        // Inherited hooks
        void                MessageReceived(BMessage* message) override;

        // Additional hooks
        BTextControl*       TextControl() const;

    private:
        // Private members
        BTextControl*       m_inputBox;
        BButton*            m_lastButton;
        BMessenger          m_target;
        std::unique_ptr<BMessage> m_message;
};

#endif /* _INPUT_ALERT_H */
