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

#include <beezer/main_menu.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/bitmap_menu_item.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/tools_menu.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/message.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_bar.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

namespace {

std::unique_ptr<widgets::MenuItem> item(const char* label, uint32 command,
                                        uint32 shortcut = 0,
                                        ModifierFlags modifiers = {}) {
  return std::make_unique<widgets::MenuItem>(
      label, std::make_unique<Message>(command), shortcut, modifiers);
}

}  // namespace

MainMenu::MainMenu(gfx::Rect frame) : widgets::MenuBar(frame, "MainMenu") {
  auto owned_file_menu = std::make_unique<widgets::Menu>(str(s_file));
  file_menu = owned_file_menu.get();
  file_menu->add_item(item(str(s_new), msg_file_new, 'N'));
  set_recent_menu(std::make_unique<widgets::Menu>(str(s_open)));
  file_menu->add_item(item(str(s_close), msg_file_close, 'W'));
  file_menu->add_separator_item();
  file_menu->add_item(item(str(s_delete), msg_file_delete));
  file_menu->add_item(item(str(s_archive_info), msg_file_archive_info));
  file_menu->add_separator_item();
  file_menu->add_item(item(str(s_password), msg_file_password));

  auto owned_edit_menu = std::make_unique<widgets::Menu>(str(s_edit));
  edit_menu = owned_edit_menu.get();
  edit_menu->add_item(item(str(s_copy), msg_edit_copy, 'C'));
  edit_menu->add_separator_item();
  auto owned_select_all_menu =
      std::make_unique<widgets::Menu>(str(s_select_all));
  select_all_menu = owned_select_all_menu.get();
  select_all_menu->add_item(item(str(s_all_dirs), msg_edit_select_all_dirs));
  select_all_menu->add_item(item(str(s_all_files), msg_edit_select_all_files));
  edit_menu->add_item(std::move(owned_select_all_menu));
  widgets::MenuItem* select_all_item = edit_menu->find_item(str(s_select_all));
  select_all_item->set_message(std::make_unique<Message>(msg_edit_select_all));
  select_all_item->set_shortcut('A', {});
  edit_menu->add_item(item(str(s_deselect_all), msg_edit_deselect_all));
  edit_menu->add_item(item(str(s_invert_selection), msg_edit_invert_selection,
                           'I', Modifier::shift));
  edit_menu->add_separator_item();
  edit_menu->add_item(item(str(s_expand_all), msg_edit_expand_all));
  edit_menu->add_item(item(str(s_expand_selected), msg_edit_expand_selected));
  edit_menu->add_item(item(str(s_collapse_all), msg_edit_collapse_all));
  edit_menu->add_item(
      item(str(s_collapse_selected), msg_edit_collapse_selected));
  edit_menu->add_separator_item();
  edit_menu->add_item(item(str(s_preferences), msg_edit_preferences));

  auto owned_actions_menu = std::make_unique<widgets::Menu>(str(s_actions));
  actions_menu = owned_actions_menu.get();
  actions_menu->add_item(item(str(s_extract), msg_actions_extract, 'X'));
  set_extract_paths_menus(
      std::make_unique<widgets::Menu>(str(s_extract_to)),
      std::make_unique<widgets::Menu>(str(s_extract_selected)));
  actions_menu->add_item(item(str(s_view), msg_actions_view, 'V'));
  actions_menu->add_item(item(str(s_open_with), msg_actions_open_with, 'O'));
  actions_menu->add_separator_item();
  actions_menu->add_item(item(str(s_test), msg_actions_test, 'T'));
  actions_menu->add_item(
      item(str(s_search_archive), msg_actions_search_archive, 'F'));
  actions_menu->add_item(
      item(str(s_comment), msg_actions_comment, 'C', Modifier::shift));
  actions_menu->add_separator_item();
  actions_menu->add_item(
      item(str(s_delete_in_actions), msg_actions_delete, 'D'));
  actions_menu->add_item(
      item(str(s_create_folder), msg_actions_create_folder, 'M'));
  actions_menu->add_item(
      item(str(s_add), msg_actions_add, 'A', Modifier::shift));

  auto owned_settings_menu = std::make_unique<widgets::Menu>(str(s_settings));
  settings_menu = owned_settings_menu.get();
  settings_menu->add_item(item(str(s_save_as_default), msg_save_as_default));
  settings_menu->add_item(item(str(s_save_to_archive), msg_save_to_archive));
  settings_menu->add_separator_item();
  settings_menu->add_item(item(str(s_toolbar), msg_toggle_toolbar));
  settings_menu->find_item(msg_toggle_toolbar)->set_marked(true);
  settings_menu->add_item(item(str(s_infobar), msg_toggle_infobar));
  settings_menu->find_item(msg_toggle_infobar)->set_marked(true);
  settings_menu->add_item(item(str(s_activity_log), msg_toggle_log));
  settings_menu->find_item(msg_toggle_log)->set_marked(true);

  auto owned_columns_sub_menu = std::make_unique<widgets::Menu>(str(s_columns));
  columns_sub_menu = owned_columns_sub_menu.get();
  columns_sub_menu->add_item(item(str(s_column_name), msg_toggle_column_name));
  columns_sub_menu->item_at(0L)->set_enabled(false);
  columns_sub_menu->add_item(item(str(s_column_size), msg_toggle_column_size));
  columns_sub_menu->add_item(
      item(str(s_column_packed), msg_toggle_column_packed));
  columns_sub_menu->add_item(
      item(str(s_column_ratio), msg_toggle_column_ratio));
  columns_sub_menu->add_item(item(str(s_column_path), msg_toggle_column_path));
  columns_sub_menu->add_item(item(str(s_column_date), msg_toggle_column_date));
  columns_sub_menu->add_item(
      item(str(s_column_method), msg_toggle_column_method));
  columns_sub_menu->add_item(item(str(s_column_crc), msg_toggle_column_crc));
  for (int32 i = 0; i < columns_sub_menu->count_items(); i++) {
    columns_sub_menu->item_at(i)->set_marked(true);
  }
  settings_menu->add_item(std::move(owned_columns_sub_menu));

  auto owned_folding_menu =
      std::make_unique<widgets::Menu>(str(s_settings_folding));
  folding_menu = owned_folding_menu.get();
  folding_menu->set_radio_mode(true);
  folding_menu->add_item(std::make_unique<widgets::MenuItem>(
      str(s_settings_folding_none), nullptr));
  folding_menu->add_item(std::make_unique<widgets::MenuItem>(
      str(s_settings_folding_one), nullptr));
  folding_menu->add_item(std::make_unique<widgets::MenuItem>(
      str(s_settings_folding_two), nullptr));
  folding_menu->add_item(std::make_unique<widgets::MenuItem>(
      str(s_settings_folding_all), nullptr));
  folding_menu->item_at(3)->set_marked(true);
  settings_menu->add_item(std::move(owned_folding_menu));

  auto owned_windows_menu = std::make_unique<widgets::Menu>(str(s_windows));
  windows_menu = owned_windows_menu.get();

  auto owned_system_menu = std::make_unique<widgets::Menu>("");
  BString str_buf = str(s_about);
  str_buf << " " << app_title << utf8_ellipsis;
  owned_system_menu->add_item(item(str(s_help), msg_file_help));
  owned_system_menu->add_separator_item();
  owned_system_menu->add_item(item(str_buf.String(), msg_file_about));
  owned_system_menu->add_separator_item();
  owned_system_menu->add_item(item(str(s_quit), msg_file_quit, 'Q'));
  auto system_item = std::make_unique<BitmapMenuItem>(
      std::move(owned_system_menu), BitmapPool::current()->small_app_icon);
  system_menu = system_item.get();

  auto owned_tools_menu = build_tools_menu();
  tools_menu = owned_tools_menu.get();

  add_item(std::move(system_item));
  add_item(std::move(owned_file_menu));
  add_item(std::move(owned_edit_menu));
  add_item(std::move(owned_actions_menu));
  add_item(std::move(owned_tools_menu));
  add_item(std::move(owned_settings_menu));
  add_item(std::move(owned_windows_menu));

  archive_context_menu =
      std::make_unique<widgets::PopUpMenu>("_cntxt", false, false);
  archive_context_menu->add_item(item(str(s_context_view), msg_actions_view));
  archive_context_menu->add_item(
      item(str(s_context_open_with), msg_actions_open_with));
  archive_context_menu->add_item(
      item(str(s_context_extract), msg_actions_extract_selected));
  archive_context_menu->add_item(
      item(str(s_context_delete), msg_actions_delete));
  archive_context_menu->add_separator_item();
  archive_context_menu->add_item(item(str(s_context_copy), msg_context_copy));
  archive_context_menu->add_separator_item();
  archive_context_menu->add_item(
      item(str(s_context_select), msg_context_select));
  archive_context_menu->add_item(
      item(str(s_context_deselect), msg_context_deselect));

  log_context_menu =
      std::make_unique<widgets::PopUpMenu>("_cntxt", false, false);
  log_context_menu->add_item(
      item(str(s_log_context_clear), msg_log_context_clear));
  log_context_menu->add_item(
      item(str(s_log_context_copy), msg_log_context_copy));
}

void MainMenu::set_recent_menu(std::unique_ptr<widgets::Menu> menu) {
  if (recent_menu != nullptr) {
    (void)file_menu->remove_item(recent_menu);
  }

  recent_menu = menu.get();
  file_menu->add_item(std::move(menu), 1);
  widgets::MenuItem* open_item = recent_menu->superitem();
  open_item->set_label(str(s_open));
  open_item->set_message(std::make_unique<Message>(msg_file_open));
  open_item->set_shortcut('O', {});
}

widgets::Menu* MainMenu::recent_menu_accessor() const { return recent_menu; }

void MainMenu::set_extract_paths_menus(
    std::unique_ptr<widgets::Menu> extract_to,
    std::unique_ptr<widgets::Menu> extract_selected) {
  // Preserve enabled/disabled state
  bool extract_sel_enabled = true;
  if (extract_paths_menu != nullptr) {
    (void)actions_menu->remove_item(extract_paths_menu);
  }
  if (extract_sel_paths_menu != nullptr) {
    extract_sel_enabled = extract_sel_paths_menu->superitem()->is_enabled();
    (void)actions_menu->remove_item(extract_sel_paths_menu);
  }

  extract_paths_menu = extract_to.get();
  actions_menu->add_item(std::move(extract_to), 1);
  widgets::MenuItem* extract_item = extract_paths_menu->superitem();
  extract_item->set_label(str(s_extract_to));
  extract_item->set_message(std::make_unique<Message>(msg_actions_extract_to));
  extract_item->set_shortcut('X', Modifier::shift);

  extract_sel_paths_menu = extract_selected.get();
  actions_menu->add_item(std::move(extract_selected), 2);
  widgets::MenuItem* extract_sel_item = extract_sel_paths_menu->superitem();
  extract_sel_item->set_label(str(s_extract_selected));
  extract_sel_item->set_message(
      std::make_unique<Message>(msg_actions_extract_selected));
  extract_sel_item->set_shortcut('S', Modifier::shift);
  extract_sel_item->set_enabled(extract_sel_enabled);
}

widgets::Menu* MainMenu::extract_paths_menu_accessor() const {
  return extract_paths_menu;
}

}  // namespace beezer_app
