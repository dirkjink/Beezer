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

#include <beezer/window_mgr.hpp>

#include <OS.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/Application.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

namespace beezer_app {

int32 WindowMgr::m_run_count = 0;

WindowMgr::WindowMgr() {
  // You only need one instance per application - critical for proper window
  // management
  if (atomic_add(&m_run_count, 1) != 0) {
    debugger("only one WindowMgr instance allowed/necessary");
  }
}

WindowMgr::~WindowMgr() { atomic_add(&m_run_count, -1); }

bool WindowMgr::add_window(const BMessenger& window, const std::string& title) {
  std::lock_guard<std::mutex> const locker(lock_);
  for (const Window& known : windows_) {
    if (known.messenger == window) {
      return false;
    }
  }

  windows_.push_back({window, title});
  return true;
}

bool WindowMgr::remove_window(const BMessenger& window) {
  bool result = false;
  {
    std::lock_guard<std::mutex> const locker(lock_);
    auto found = std::ranges::find_if(windows_, [&window](const Window& known) {
      return known.messenger == window;
    });
    if (found != windows_.end()) {
      windows_.erase(found);
      result = true;
    }
  }

  update_from(window, false);
  return result;
}

void WindowMgr::set_title(const BMessenger& window, const std::string& title) {
  std::lock_guard<std::mutex> const locker(lock_);
  for (Window& known : windows_) {
    if (known.messenger == window) {
      known.title = title;
    }
  }
}

std::vector<WindowMgr::Window> WindowMgr::windows() const {
  std::lock_guard<std::mutex> const locker(lock_);
  return windows_;
}

int32 WindowMgr::count_windows() const {
  std::lock_guard<std::mutex> const locker(lock_);
  return (int32)windows_.size();
}

void WindowMgr::update_from(const BMessenger& source_wnd,
                            bool update_be_app) const {
  update_from(source_wnd, BMessage(msg_broadcast_status), update_be_app);
}

void WindowMgr::update_from(const BMessenger& source_wnd,
                            const BMessage& message, bool update_be_app) const {
  for (const Window& window : windows()) {
    if (window.messenger != source_wnd) {
      (void)window.messenger.SendMessage(message);
    }
  }

  if (update_be_app) {
    (void)AppMessenger().SendMessage(message);
  }
}

}  // namespace beezer_app
