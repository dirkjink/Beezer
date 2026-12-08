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
#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextView.hpp>

#include <beezer/BitmapPool.hpp>
#include <beezer/CommentWindow.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/StaticBitmapView.hpp>
#include <beezer/UIConstants.hpp>



CommentWindow::CommentWindow(const BMessenger& callerWindow, const char* archiveName, const char* commentText,
                             const BFont* displayFont)
    : BWindow(gfx::Rect{0, 0, 591, 291}, str(S_COMMENT_WINDOW_TITLE), BWindowLook::Floating,
              callerWindow.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::Normal,
              BWindowFlag::AutoUpdateSizeLimits),
      m_callerWindow(callerWindow)
{
    if (m_callerWindow.IsValid())
        (void)AddToSubset(m_callerWindow);

    // Get comment icon, construct comment holding view etc.
    SharedBitmap commentBmp = BitmapPool::LoadAppVector("Img:Comment", 32, 32);
    auto commentBmpView = std::make_unique<StaticBitmapView>(gfx::Rect{0, 0, 32, 32}, "CommentWindow:commentBmpView",
                                                             commentBmp);

    // Add the file name string view (align it vertically with the icon view)
    auto fileNameStr = std::make_unique<BStringView>("CommentWindow:FileNameView", archiveName);
    fileNameStr->SetFont(BFont::Bold());

    auto textView = std::make_unique<BTextView>("CommentWindow:TextView", displayFont, nullptr,
                                                BViewFlag::WillDraw);
    m_textView = textView.get();
    m_textView->SetWordWrap(false);
    m_textView->SetText(commentText != NULL ? commentText : "");
    for (char key : {keys::kInsert, keys::kEscape, keys::kDelete, keys::kTab, keys::kFunctionKey,
                       keys::kPageUp, keys::kPageDown, keys::kHome, keys::kEnd})
    {
        m_textView->DisallowChar(static_cast<unsigned char>(key));
    }
    m_textView->SetMaxBytes(32768L);
    auto scrollView = std::make_unique<BScrollView>("CommentWindow:ScrollView", std::move(textView),
                                                    BViewFlag::WillDraw, true, true, BBorderStyle::Plain);

    auto saveButton = std::make_unique<BButton>("CommentWindow:SaveButton", str(S_COMMENT_WINDOW_SAVE),
                                                std::make_unique<BMessage>(M_SAVE_COMMENT));
    auto closeButton = std::make_unique<BButton>("CommentWindow:CloseButton", str(S_COMMENT_WINDOW_CLOSE),
                                                 std::make_unique<BMessage>(kQuitRequested));

    BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
        .AddGroup(BOrientation::Horizontal)
            .AddStrut(30)
            .Add(std::move(commentBmpView), 0.0f)
            .Add(std::move(fileNameStr), 1.0f)
            .AddGlue()
            .SetInsets(K_MARGIN, K_MARGIN, K_MARGIN, K_MARGIN)
        .End()
        .Add(std::move(scrollView))
        .AddGroup(BOrientation::Horizontal)
            .AddGlue()
            .Add(std::move(closeButton), 0.0f)
            .Add(std::move(saveButton), 0.0f)
            .SetInsets(K_MARGIN, K_MARGIN, K_MARGIN, K_MARGIN)
        .End();

    // Center our window on screen
    CenterOnScreen();
    m_textView->MakeFocus(true);

    // Load from prefs the window dimensions
    if (_prefs_windows.FindBoolDef(kPfCommentWnd, true))
    {
        if (auto frame = _prefs_windows.FindRect(kPfCommentWndFrame))
        {
            MoveTo({frame->x0, frame->y0});
            ResizeTo(frame->Width(), frame->Height());
        }
    }
}



bool CommentWindow::QuitRequested()
{
    if (_prefs_windows.FindBoolDef(kPfCommentWnd, true))
        (void)_prefs_windows.SetRect(kPfCommentWndFrame, Frame());

    return BWindow::QuitRequested();
}



void CommentWindow::MessageReceived(BMessage* message)
{
    switch (message->what)
    {
        case M_SAVE_COMMENT:
        {
            // Let the main window handle talking with the archiver to write the comments
            // We will just pass it the comment (if any) as a field in a BMessage
            BMessage saveMessage(M_SAVE_COMMENT);
            std::string_view commentStr = m_textView->Text();
            if (commentStr.empty() == false)
                (void)saveMessage.AddString(kCommentContent, commentStr);
            (void)m_callerWindow.SendMessage(saveMessage);
            (void)PostMessage(kQuitRequested);
            break;
        }

        default:
            BWindow::MessageReceived(message);
            break;
    }
}
