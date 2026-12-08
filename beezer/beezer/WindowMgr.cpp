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

#include <libngui/Application.hpp>
#include <libngui/Message.hpp>

#include <algorithm>

#include <libbeezer/MsgConstants.hpp>
#include <beezer/WindowMgr.hpp>



int32 WindowMgr::m_runCount = 0;



WindowMgr::WindowMgr()
{
    // You only need one instance per application - critical for proper window management
    if (atomic_add(&m_runCount, 1) != 0)
        debugger("only one WindowMgr instance allowed/necessary");
}



WindowMgr::~WindowMgr()
{
    atomic_add(&m_runCount, -1);
}



bool WindowMgr::AddWindow(const BMessenger& window, const std::string& title)
{
    std::lock_guard<std::mutex> locker(m_lock);
    for (const Window& known : m_windows)
    {
        if (known.messenger == window)
            return false;
    }

    m_windows.push_back({window, title});
    return true;
}



bool WindowMgr::RemoveWindow(const BMessenger& window)
{
    bool result = false;
    {
        std::lock_guard<std::mutex> locker(m_lock);
        auto found = std::find_if(m_windows.begin(), m_windows.end(),
                                  [&window](const Window& known) { return known.messenger == window; });
        if (found != m_windows.end())
        {
            m_windows.erase(found);
            result = true;
        }
    }

    UpdateFrom(window, false);
    return result;
}



void WindowMgr::SetTitle(const BMessenger& window, const std::string& title)
{
    std::lock_guard<std::mutex> locker(m_lock);
    for (Window& known : m_windows)
    {
        if (known.messenger == window)
            known.title = title;
    }
}



std::vector<WindowMgr::Window> WindowMgr::Windows() const
{
    std::lock_guard<std::mutex> locker(m_lock);
    return m_windows;
}



int32 WindowMgr::CountWindows() const
{
    std::lock_guard<std::mutex> locker(m_lock);
    return (int32)m_windows.size();
}



void WindowMgr::UpdateFrom(const BMessenger& sourceWnd, bool updateBeApp)
{
    UpdateFrom(sourceWnd, BMessage(M_BROADCAST_STATUS), updateBeApp);
}



void WindowMgr::UpdateFrom(const BMessenger& sourceWnd, const BMessage& message, bool updateBeApp)
{
    for (const Window& window : Windows())
    {
        if (window.messenger != sourceWnd)
            (void)window.messenger.SendMessage(message);
    }

    if (updateBeApp)
        (void)AppMessenger().SendMessage(message);
}
