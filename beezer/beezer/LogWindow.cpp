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

#include <libngui/AppDefs.hpp>
#include <libngui/GroupLayout.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/TextView.hpp>

#include <beezer/LogWindow.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>



LogWindow::LogWindow(const BMessenger& callerWindow, const char* title, const char* logText,
                     const BFont* displayFont)
    : BWindow(gfx::Rect{80, 140, 606, 356}, title, BWindowLook::Floating,
              callerWindow.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::ModalApp,
              BWindowFlag::AutoUpdateSizeLimits)
{
    if (callerWindow.IsValid())
        (void)AddToSubset(callerWindow);

    auto textView = std::make_unique<BTextView>("LogWindow:TextView", displayFont, nullptr,
                                                BViewFlag::WillDraw | BViewFlag::FrameEvents);
    BTextView* text = textView.get();
    text->SetText(logText != NULL ? logText : "");
    text->SetWordWrap(false);
    text->MakeEditable(false);
    auto scrollView = std::make_unique<BScrollView>("LogWindow:ScrollView", std::move(textView),
                                                    BViewFlag::WillDraw, true, true, BBorderStyle::Plain);
    BLayoutBuilder::Group<>(this, BOrientation::Vertical)
        .Add(std::move(scrollView));

    AddShortcut('w', BModifier::Command, std::make_unique<BMessage>(kQuitRequested));

    // Center window on-screen
    CenterOnScreen();

    // Load from prefs if it allows
    if (_prefs_windows.FindBoolDef(kPfLogWnd, true))
    {
        if (auto frame = _prefs_windows.FindRect(kPfLogWndFrame))
        {
            MoveTo({frame->x0, frame->y0});
            ResizeTo(frame->Width(), frame->Height());
        }
    }
}



bool LogWindow::QuitRequested()
{
    if (_prefs_windows.FindBoolDef(kPfLogWnd, true))
        (void)_prefs_windows.SetRect(kPfLogWndFrame, Frame());

    return BWindow::QuitRequested();
}
