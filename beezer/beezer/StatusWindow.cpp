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

#include <OS.h>

#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/GroupLayout.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/StringView.hpp>

#include <chrono>

#include <beezer/AppConstants.hpp>
#include <beezer/BarberPole.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/StartupWindow.hpp>
#include <beezer/StaticBitmapView.hpp>
#include <beezer/StatusWindow.hpp>
#include <beezer/UIConstants.hpp>



StatusWindow::StatusWindow(const char* title, const BMessenger& callerWindow, const char* text, volatile bool* cancel)
    : BWindow(gfx::Rect{0, 0, 301, 1}, title, BWindowLook::Modal,
              callerWindow.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::Normal,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable | BWindowFlag::NotClosable
              | BWindowFlag::AutoUpdateSizeLimits)
{
    if (callerWindow.IsValid())
        (void)AddToSubset(callerWindow);

    SharedBitmap icon = BitmapPool::LoadAppVector("Img:WarnAlert", 32, 32);
    auto iconView = std::make_unique<StaticBitmapView>(gfx::Rect{0, 0, 32, 32}, "StatusWindow:iconView", icon);
    iconView->SetExplicitMinSize({32, 32});
    iconView->SetExplicitMaxSize({32, 32});
    auto titleStrView = std::make_unique<HeadingView>("StatusWindow:StringView", title, K_STARTUP_MAIN_HEADING);
    auto barberPole = std::make_unique<BarberPole>(gfx::Rect{0, 0, 2, 2}, "StatusWindow::BarberPole");
    m_barberPole = barberPole.get();
    float poleWidth, poleHeight;
    m_barberPole->GetPreferredSize(&poleWidth, &poleHeight);
    m_barberPole->SetExplicitMinSize({poleWidth, 16});
    m_barberPole->SetExplicitMaxSize({poleWidth, 16});
    auto textLabel = std::make_unique<BStringView>("StatusWindow:StringView", text);

    BLayoutBuilder::Group<> layout(this, BOrientation::Vertical);
    layout.AddGroup(BOrientation::Horizontal)
              .Add(std::move(iconView), 0)
              .AddGroup(BOrientation::Vertical, 0)
                  .Add(std::move(titleStrView))
                  .AddGroup(BOrientation::Horizontal)
                      .Add(std::move(barberPole), 0)
                      .Add(std::move(textLabel))
                      .AddGlue()
                  .End()
              .End()
              .AddGlue()
          .End()
          .SetInsets(4 * K_MARGIN, 2 * K_MARGIN, 4 * K_MARGIN, 2 * K_MARGIN);

    if (cancel != NULL)
    {
        layout.AddGroup(BOrientation::Horizontal, 0)
                  .AddGlue()
                  .Add(std::make_unique<BButton>("StatusWindow:CancelButton", str(S_STOP_OPERATION),
                                                 std::make_unique<BMessage>(M_STOP_OPERATION)))
                  .AddGlue()
              .End();
    }

    // Center our window on screen
    ResizeToPreferred();
    CenterOnScreen();

    SetPulseRate(std::chrono::microseconds(K_BARBERPOLE_PULSERATE));
    m_barberPole->SetValue(true, false);
    if (cancel)
        *cancel = false;

    m_cancel = cancel;
}



void StatusWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_STOP_OPERATION:
        {
            m_barberPole->SetValue(false, false);
            if (m_cancel)
                *m_cancel = true;

            break;
        }

        case M_CLOSE:
        {
            snooze(70000);
            m_barberPole->SetValue(false, false);
            Quit();
            break;
        }

        default:
        {
            BWindow::MessageReceived(message);
            break;
        }
    }
}
