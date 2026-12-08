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

#include <String.h>

#include <libngui/Clipboard.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/Window.hpp>

#include <ctype.h>
#include <span>
#include <string.h>

#include <beezer/LogTextView.hpp>
#include <libbeezer/MsgConstants.hpp>



LogTextView::LogTextView(gfx::Rect frame, const char* name, BResizingMode resizeMask, BViewFlags flags)
    : BTextView(frame, name, kInternalTextRect, resizeMask, flags)
{
    InitSelf();
}



void LogTextView::InitSelf()
{
    m_contextMenu = NULL;
    MakeEditable(false);
    SetWordWrap(false);
}



void LogTextView::SetContextMenu(BPopUpMenu* contextMenu)
{
    m_contextMenu = contextMenu;
}



void LogTextView::AddText(const char* text, bool newLine, bool capitalizeFirstLetter, bool trimLeadingSpaces)
{
    // NewGUI port: appends at the end (Haiku's version inserted before the last character, which
    // put a newline before the text of the first line too and the text before the end of the last)
    if (text == NULL)
        return;

    if (newLine == true && TextLength() > 0)
        Insert(TextLength(), "\n");

    // Skip all leading spaces
    if (trimLeadingSpaces == true)
        while (*text == ' ')
            text++;

    BString outText = text;
    outText.RemoveAll("\n");
    if (capitalizeFirstLetter == true && outText.Length() > 0)
        outText.SetByteAt(0, (char)toupper(outText.ByteAt(0)));

    Insert(TextLength(), outText.String());
    Select(TextLength(), TextLength());
    ScrollToSelection();
}



void LogTextView::MouseDown(gfx::Point point)
{
    const BMessage* msg = Window()->CurrentMessage();
    const int32 button = msg != NULL ? msg->GetInt32("buttons", 1) : 1;

    // Detect right click for context menu popup
    if (button == 2 && m_contextMenu != NULL && TextLength() > 0)
    {
        BMessenger window(Window());
        BPopUpMenu::GoOptions options;
        (void)m_contextMenu->Go(ConvertToScreen(point), options, [window](BMenuItem* selectedItem)
        {
            if (selectedItem != NULL && selectedItem->Message() != NULL)
                (void)window.SendMessage(*selectedItem->Message());
        });
    }
    else           // Bug Fix -- else added, otherwise selection will take place after RIGHT-click
        BTextView::MouseDown(point);
}



void LogTextView::Copy()
{
    // If no selection, copy all the text, else copy only the selected text.
    int32 selStart, selEnd;
    GetSelection(&selStart, &selEnd);
    if (selStart == selEnd)
    {
        std::string_view text = Text();
        if (text.empty())
            return;

        BClipboard& clipboard = BClipboard::System();
        if (clipboard.Lock())
        {
            (void)clipboard.Clear();
            if (BMessage* clip = clipboard.Data())
            {
                (void)clip->AddData("text/plain", BTypeCode::Mime, std::as_bytes(std::span(text.data(), text.size())));
                (void)clipboard.Commit();
            }
            clipboard.Unlock();
        }
    }
    else
    {
        BTextView::Copy(&BClipboard::System());

        // Now remove the selection (if there was any)
        Select(selEnd, selEnd);
    }
}



void LogTextView::MakeFocus(bool focused)
{
    if (Window() != NULL)
        (void)Window()->PostMessage(M_GOT_FOCUS);
    BTextView::MakeFocus(focused);
}
