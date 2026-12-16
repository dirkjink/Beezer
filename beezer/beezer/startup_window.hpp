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

#include <string>

namespace beezer_app {

class ImageButton;
class RecentMgr;

constexpr std::uint32_t msg_close_startup = 'stcl';

// A label in a color of its own (Haiku's version set the high color of a
// BStringView, which NewGUI's Label has not)
class HeadingView : public View {
 public:
  HeadingView(const char* name, const char* text, const gfx::Color& color);

  void draw(look::DrawContext& context) override;
  void get_preferred_size(float* width, float* height) override;
  [[nodiscard]] const std::string& text() const;

 private:
  std::string text_;
  gfx::Color color_;
};

class StartupWindow : public Window {
 public:
  // NewGUI port: the window shows itself only when show() is called (after
  // Looper::run()); Haiku's showed itself in the constructor. wants_to_show()
  // says whether the preferences want it shown (startup action 0), else the
  // constructor asked the application for a new or opened archive instead.
  StartupWindow(RecentMgr* recent_mgr, bool startup);
  // Tells the application it is gone (Haiku's version did in Quit(), which
  // NewGUI's windows do not let override)
  ~StartupWindow() override;
  StartupWindow(const StartupWindow&) = delete;
  StartupWindow& operator=(const StartupWindow&) = delete;
  StartupWindow(StartupWindow&&) = delete;
  StartupWindow& operator=(StartupWindow&&) = delete;

  // Inherited hooks
  void message_received(Message* message) override;
  bool quit_requested() override;

  bool wants_to_show() const;

 protected:
  void show_menu_below(std::unique_ptr<widgets::PopUpMenu> menu,
                       ImageButton* button);

  // Protected members
  HeadingView* heading_view_;
  ImageButton *create_btn_, *open_btn_, *open_recent_btn_, *tools_btn_,
      *prefs_btn_;
  RecentMgr* recent_mgr_;
  bool wants_to_show_{false};
};

}  // namespace beezer_app
