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
#include <libngui/widgets/menu_bar.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <memory>

namespace beezer_app {

class BitmapMenuItem;

// NewGUI port: the menu bar owns its menus (NewGUI's menus own their items),
// the members point into it. The "extract to" and "extract selected" menus come
// in a pair from the caller (Haiku's version copied one into the other by
// archiving it).
class MainMenu : public widgets::MenuBar {
 public:
  MainMenu(gfx::Rect frame);

  // Public hooks
  void set_recent_menu(std::unique_ptr<widgets::Menu> menu);
  void set_extract_paths_menus(std::unique_ptr<widgets::Menu> extract_to,
                               std::unique_ptr<widgets::Menu> extract_selected);
  [[nodiscard]] widgets::Menu* recent_menu_accessor() const;
  [[nodiscard]] widgets::Menu* extract_paths_menu_accessor() const;

  // Public members
  widgets::Menu *file_menu, *recent_menu{nullptr}, *extract_paths_menu{nullptr},
      *extract_sel_paths_menu{nullptr}, *edit_menu, *select_all_menu,
      *actions_menu, *columns_sub_menu, *sort_by_sub_menu{nullptr},
      *sort_order_sub_menu{nullptr}, *folding_menu, *tools_menu, *windows_menu,
      *settings_menu;
  std::unique_ptr<widgets::PopUpMenu> archive_context_menu, log_context_menu;
  BitmapMenuItem* system_menu;
};

}  // namespace beezer_app
