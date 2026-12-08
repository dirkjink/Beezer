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
#include <String.h>

#include <libngui/Button.hpp>
#include <libngui/GroupLayout.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/StatusBar.hpp>

#include <chrono>

#include <beezer/AppConstants.hpp>
#include <libbeezer/Archiver.hpp>
#include <beezer/BarberPole.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/ProgressWindow.hpp>
#include <beezer/StartupWindow.hpp>
#include <beezer/StaticBitmapView.hpp>
#include <beezer/UIConstants.hpp>



ProgressWindow::ProgressWindow(const BMessenger& callerWindow, BMessage* actionMessage, volatile bool*& cancel)
    : BWindow(gfx::Rect{0, 0, 371, 1}, "", BWindowLook::Modal,
              callerWindow.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::Normal,
              // NewGUI has no B_NOT_V_RESIZABLE; the layout keeps the height fixed
              BWindowFlag::NotZoomable | BWindowFlag::NotClosable | BWindowFlag::AutoUpdateSizeLimits),
      m_progressCount(1L),
      m_cancel(false)
{
    if (callerWindow.IsValid())
        (void)AddToSubset(callerWindow);

    const char* iconName = NULL;
    switch (actionMessage->what)
    {
        case M_EXTRACT_TO: case M_EXTRACT_SELECTED_TO:
            iconName = "Img:ExtractStatus";
            break;

        case M_ACTIONS_DELETE:
            iconName = "Img:DeleteStatus";
            break;

        case M_ACTIONS_TEST:
            iconName = "Img:TestStatus";
            break;

        case M_ACTIONS_ADD:
            iconName = "Img:AddStatus";
            break;
        default:
            break;
    }
    const int32 fileCount = actionMessage->GetInt32(kCount, 0);
    const std::string action(actionMessage->GetString(kProgressAction, ""));
    const std::string prepareString(actionMessage->GetString(kPreparing, ""));

    auto iconView = std::make_unique<StaticBitmapView>(gfx::Rect{0, 0, 32, 32}, "ProgressWindow:iconView",
                                                       iconName != NULL ? BitmapPool::LoadAppVector(iconName, 32, 32)
                                                                        : nullptr);
    iconView->SetExplicitMinSize({32, 32});
    iconView->SetExplicitMaxSize({32, 32});
    auto strView = std::make_unique<HeadingView>("ProgressWindow:StringView", action.c_str(), K_STARTUP_MAIN_HEADING);

    auto statusBar = std::make_unique<BStatusBar>("ProgressWindow:StatusBar");
    m_statusBar = statusBar.get();
    m_statusBar->SetText(prepareString);
    m_statusBar->SetBarHeight(K_PROGRESSBAR_HEIGHT);
    m_statusBar->SetBarColor(K_PROGRESS_COLOR);
    m_statusBar->SetMaxValue(static_cast<float>(fileCount));
    m_fileCount = fileCount;

    auto cancelButton = std::make_unique<BButton>("ProgressWindow:CancelButton", str(S_STOP_OPERATION),
                                                  std::make_unique<BMessage>(M_STOP_OPERATION));
    m_cancelButton = cancelButton.get();

    // FIXME? this doesn't show up unless the SetValue call is changed below
    // leaving it as is for now
    auto barberPole = std::make_unique<BarberPole>(gfx::Rect{0, 0, 2, 2}, "ProgressWindow::BarberPole");
    m_barberPole = barberPole.get();

    BLayoutBuilder::Group<>(this, BOrientation::Vertical)
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(iconView), 0)
            .AddGroup(BOrientation::Vertical, 0)
                .AddGroup(BOrientation::Horizontal)
                    .Add(std::move(strView), 0)
                    .AddGlue()
                .End()
                .AddGroup(BOrientation::Horizontal)
                    .Add(std::move(barberPole), 0)
                    .Add(std::move(statusBar))
                .End()
            .End()
        .End()
        .AddGroup(BOrientation::Horizontal)
            .AddGlue()
            .Add(std::move(cancelButton), 0)
        .End()
        .SetInsets(4 * K_MARGIN, 2 * K_MARGIN, 4 * K_MARGIN, 2 * K_MARGIN);

    // Center window on-screen & set the constraints
    ResizeToPreferred();
    if (Frame().Width() < 371)
        ResizeTo(371, Frame().Height());
    CenterOnScreen();

    cancel = &m_cancel;
    m_barberPole->SetValue(false, false);
    SetPulseRate(std::chrono::microseconds(K_BARBERPOLE_PULSERATE));
}



ProgressWindow::~ProgressWindow()
{
}



void ProgressWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case BZR_UPDATE_PROGRESS:
        {
            BString fileCountUpdateStr;
            fileCountUpdateStr << m_progressCount++ << " of " << m_fileCount;
            m_statusBar->Update(1.0f, message->GetString("text", ""), fileCountUpdateStr.String());
            (void)message->SendReply(BMessage('repl'));
            break;
        }

        case M_STOP_OPERATION:
        {
            m_barberPole->SetValue(false, false);
            m_cancel = true;
            break;
        }

        case M_CLOSE:
        {
            // The below fills the status bar fully - for example, gzip tests only 1 file
            // even in a tar.gzip (which has many files) thus the status won't fill fully
            // hence, we do this for it - but maybe we shouldn't be doing it ... don't know
            // Hmm, we don't do it for canceled operations
            if (m_cancel == false)
            {
                float currentValue = m_statusBar->CurrentValue();
                float maxValue = m_statusBar->MaxValue();
                if (currentValue < maxValue)
                    m_statusBar->Update(maxValue - currentValue);

                snooze(65000);
            }

            // Added minor time delay so that window doesn't close before progress bar updates
            snooze(90000);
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
