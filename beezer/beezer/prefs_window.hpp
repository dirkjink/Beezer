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

#pragma once

#include <beezer/namespaces.hpp>

#include <libbeezer/newgui.hpp>
#include <libngui/window.hpp>

#include <vector>

namespace beezer_app {

class BevelView;
class PrefsView;

constexpr std::uint32_t msg_close_prefs = 'clpf';
constexpr std::uint32_t msg_save_prefs = 'svpf';
constexpr std::uint32_t msg_prefs_panel_selected = 'pspf';

// NewGUI port: the caller shows it and hands it to Looper::run(); it tells the
// application when it closes (msg_close_prefs, from the destructor: Quit() is
// not virtual in NewGUI).
class PrefsWindow : public Window {
 public:
  PrefsWindow();
  ~PrefsWindow() override;
  PrefsWindow(const PrefsWindow&) = delete;
  PrefsWindow& operator=(const PrefsWindow&) = delete;
  PrefsWindow(PrefsWindow&&) = delete;
  PrefsWindow& operator=(PrefsWindow&&) = delete;

  // Inherited hooks
  bool quit_requested() override;
  void message_received(Message* message) override;

 private:
  // Private hooks
  void add_controls();
  void set_active_panel(PrefsView* panel);

  // Private members
  gfx::Rect panel_frame_{};
  std::vector<PrefsView*> panel_list_;
  PrefsView* current_panel_{nullptr};
  BevelView* back_view_{};
  widgets::ListView* list_view_{};
  widgets::TextView* desc_text_view_{};
};

}  // namespace beezer_app
