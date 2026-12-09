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
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuBar.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/gfx/Rect.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

namespace {

std::unique_ptr<BMenuItem> item(const char* label, uint32 command,
                                uint32 shortcut = 0,
                                BModifierFlags modifiers = {}) {
  return std::make_unique<BMenuItem>(label, std::make_unique<BMessage>(command),
                                     shortcut, modifiers);
}

}  // namespace

MainMenu::MainMenu(gfx::Rect frame) : BMenuBar(frame, "MainMenu") {
  auto owned_file_menu = std::make_unique<BMenu>(str(s_file));
  file_menu = owned_file_menu.get();
  file_menu->AddItem(item(str(s_new), msg_file_new, 'N'));
  set_recent_menu(std::make_unique<BMenu>(str(s_open)));
  file_menu->AddItem(item(str(s_close), msg_file_close, 'W'));
  file_menu->AddSeparatorItem();
  file_menu->AddItem(item(str(s_delete), msg_file_delete));
  file_menu->AddItem(item(str(s_archive_info), msg_file_archive_info));
  file_menu->AddSeparatorItem();
  file_menu->AddItem(item(str(s_password), msg_file_password));

  auto owned_edit_menu = std::make_unique<BMenu>(str(s_edit));
  edit_menu = owned_edit_menu.get();
  edit_menu->AddItem(item(str(s_copy), msg_edit_copy, 'C'));
  edit_menu->AddSeparatorItem();
  auto owned_select_all_menu = std::make_unique<BMenu>(str(s_select_all));
  select_all_menu = owned_select_all_menu.get();
  select_all_menu->AddItem(item(str(s_all_dirs), msg_edit_select_all_dirs));
  select_all_menu->AddItem(item(str(s_all_files), msg_edit_select_all_files));
  edit_menu->AddItem(std::move(owned_select_all_menu));
  BMenuItem* select_all_item = edit_menu->FindItem(str(s_select_all));
  select_all_item->SetMessage(std::make_unique<BMessage>(msg_edit_select_all));
  select_all_item->SetShortcut('A', {});
  edit_menu->AddItem(item(str(s_deselect_all), msg_edit_deselect_all));
  edit_menu->AddItem(item(str(s_invert_selection), msg_edit_invert_selection,
                          'I', BModifier::Shift));
  edit_menu->AddSeparatorItem();
  edit_menu->AddItem(item(str(s_expand_all), msg_edit_expand_all));
  edit_menu->AddItem(item(str(s_expand_selected), msg_edit_expand_selected));
  edit_menu->AddItem(item(str(s_collapse_all), msg_edit_collapse_all));
  edit_menu->AddItem(
      item(str(s_collapse_selected), msg_edit_collapse_selected));
  edit_menu->AddSeparatorItem();
  edit_menu->AddItem(item(str(s_preferences), msg_edit_preferences));

  auto owned_actions_menu = std::make_unique<BMenu>(str(s_actions));
  actions_menu = owned_actions_menu.get();
  actions_menu->AddItem(item(str(s_extract), msg_actions_extract, 'X'));
  set_extract_paths_menus(std::make_unique<BMenu>(str(s_extract_to)),
                          std::make_unique<BMenu>(str(s_extract_selected)));
  actions_menu->AddItem(item(str(s_view), msg_actions_view, 'V'));
  actions_menu->AddItem(item(str(s_open_with), msg_actions_open_with, 'O'));
  actions_menu->AddSeparatorItem();
  actions_menu->AddItem(item(str(s_test), msg_actions_test, 'T'));
  actions_menu->AddItem(
      item(str(s_search_archive), msg_actions_search_archive, 'F'));
  actions_menu->AddItem(
      item(str(s_comment), msg_actions_comment, 'C', BModifier::Shift));
  actions_menu->AddSeparatorItem();
  actions_menu->AddItem(
      item(str(s_delete_in_actions), msg_actions_delete, 'D'));
  actions_menu->AddItem(
      item(str(s_create_folder), msg_actions_create_folder, 'M'));
  actions_menu->AddItem(
      item(str(s_add), msg_actions_add, 'A', BModifier::Shift));

  auto owned_settings_menu = std::make_unique<BMenu>(str(s_settings));
  settings_menu = owned_settings_menu.get();
  settings_menu->AddItem(item(str(s_save_as_default), msg_save_as_default));
  settings_menu->AddItem(item(str(s_save_to_archive), msg_save_to_archive));
  settings_menu->AddSeparatorItem();
  settings_menu->AddItem(item(str(s_toolbar), msg_toggle_toolbar));
  settings_menu->FindItem(msg_toggle_toolbar)->SetMarked(true);
  settings_menu->AddItem(item(str(s_infobar), msg_toggle_infobar));
  settings_menu->FindItem(msg_toggle_infobar)->SetMarked(true);
  settings_menu->AddItem(item(str(s_activity_log), msg_toggle_log));
  settings_menu->FindItem(msg_toggle_log)->SetMarked(true);

  auto owned_columns_sub_menu = std::make_unique<BMenu>(str(s_columns));
  columns_sub_menu = owned_columns_sub_menu.get();
  columns_sub_menu->AddItem(item(str(s_column_name), msg_toggle_column_name));
  columns_sub_menu->ItemAt(0L)->SetEnabled(false);
  columns_sub_menu->AddItem(item(str(s_column_size), msg_toggle_column_size));
  columns_sub_menu->AddItem(
      item(str(s_column_packed), msg_toggle_column_packed));
  columns_sub_menu->AddItem(item(str(s_column_ratio), msg_toggle_column_ratio));
  columns_sub_menu->AddItem(item(str(s_column_path), msg_toggle_column_path));
  columns_sub_menu->AddItem(item(str(s_column_date), msg_toggle_column_date));
  columns_sub_menu->AddItem(
      item(str(s_column_method), msg_toggle_column_method));
  columns_sub_menu->AddItem(item(str(s_column_crc), msg_toggle_column_crc));
  for (int32 i = 0; i < columns_sub_menu->CountItems(); i++) {
    columns_sub_menu->ItemAt(i)->SetMarked(true);
  }
  settings_menu->AddItem(std::move(owned_columns_sub_menu));

  auto owned_folding_menu = std::make_unique<BMenu>(str(s_settings_folding));
  folding_menu = owned_folding_menu.get();
  folding_menu->SetRadioMode(true);
  folding_menu->AddItem(
      std::make_unique<BMenuItem>(str(s_settings_folding_none), nullptr));
  folding_menu->AddItem(
      std::make_unique<BMenuItem>(str(s_settings_folding_one), nullptr));
  folding_menu->AddItem(
      std::make_unique<BMenuItem>(str(s_settings_folding_two), nullptr));
  folding_menu->AddItem(
      std::make_unique<BMenuItem>(str(s_settings_folding_all), nullptr));
  folding_menu->ItemAt(3)->SetMarked(true);
  settings_menu->AddItem(std::move(owned_folding_menu));

  auto owned_windows_menu = std::make_unique<BMenu>(str(s_windows));
  windows_menu = owned_windows_menu.get();

  auto owned_system_menu = std::make_unique<BMenu>("");
  BString str_buf = str(s_about);
  str_buf << " " << K_APP_TITLE << B_UTF8_ELLIPSIS;
  owned_system_menu->AddItem(item(str(s_help), msg_file_help));
  owned_system_menu->AddSeparatorItem();
  owned_system_menu->AddItem(item(str_buf.String(), msg_file_about));
  owned_system_menu->AddSeparatorItem();
  owned_system_menu->AddItem(item(str(s_quit), msg_file_quit, 'Q'));
  auto system_item = std::make_unique<BitmapMenuItem>(
      std::move(owned_system_menu), glob_bitmap_pool->small_app_icon);
  system_menu = system_item.get();

  auto owned_tools_menu = build_tools_menu();
  tools_menu = owned_tools_menu.get();

  AddItem(std::move(system_item));
  AddItem(std::move(owned_file_menu));
  AddItem(std::move(owned_edit_menu));
  AddItem(std::move(owned_actions_menu));
  AddItem(std::move(owned_tools_menu));
  AddItem(std::move(owned_settings_menu));
  AddItem(std::move(owned_windows_menu));

  archive_context_menu = std::make_unique<BPopUpMenu>("_cntxt", false, false);
  archive_context_menu->AddItem(item(str(s_context_view), msg_actions_view));
  archive_context_menu->AddItem(
      item(str(s_context_open_with), msg_actions_open_with));
  archive_context_menu->AddItem(
      item(str(s_context_extract), msg_actions_extract_selected));
  archive_context_menu->AddItem(
      item(str(s_context_delete), msg_actions_delete));
  archive_context_menu->AddSeparatorItem();
  archive_context_menu->AddItem(item(str(s_context_copy), msg_context_copy));
  archive_context_menu->AddSeparatorItem();
  archive_context_menu->AddItem(
      item(str(s_context_select), msg_context_select));
  archive_context_menu->AddItem(
      item(str(s_context_deselect), msg_context_deselect));

  log_context_menu = std::make_unique<BPopUpMenu>("_cntxt", false, false);
  log_context_menu->AddItem(
      item(str(s_log_context_clear), msg_log_context_clear));
  log_context_menu->AddItem(
      item(str(s_log_context_copy), msg_log_context_copy));
}

MainMenu::~MainMenu() = default;

void MainMenu::set_recent_menu(std::unique_ptr<BMenu> menu) {
  if (recent_menu != nullptr) {
    (void)file_menu->RemoveItem(recent_menu);
  }

  recent_menu = menu.get();
  file_menu->AddItem(std::move(menu), 1);
  BMenuItem* open_item = recent_menu->Superitem();
  open_item->SetLabel(str(s_open));
  open_item->SetMessage(std::make_unique<BMessage>(msg_file_open));
  open_item->SetShortcut('O', {});
}

BMenu* MainMenu::recent_menu_accessor() const { return recent_menu; }

void MainMenu::set_extract_paths_menus(
    std::unique_ptr<BMenu> extract_to,
    std::unique_ptr<BMenu> extract_selected) {
  // Preserve enabled/disabled state
  bool extract_sel_enabled = true;
  if (extract_paths_menu != nullptr) {
    (void)actions_menu->RemoveItem(extract_paths_menu);
  }
  if (extract_sel_paths_menu != nullptr) {
    extract_sel_enabled = extract_sel_paths_menu->Superitem()->IsEnabled();
    (void)actions_menu->RemoveItem(extract_sel_paths_menu);
  }

  extract_paths_menu = extract_to.get();
  actions_menu->AddItem(std::move(extract_to), 1);
  BMenuItem* extract_item = extract_paths_menu->Superitem();
  extract_item->SetLabel(str(s_extract_to));
  extract_item->SetMessage(std::make_unique<BMessage>(msg_actions_extract_to));
  extract_item->SetShortcut('X', BModifier::Shift);

  extract_sel_paths_menu = extract_selected.get();
  actions_menu->AddItem(std::move(extract_selected), 2);
  BMenuItem* extract_sel_item = extract_sel_paths_menu->Superitem();
  extract_sel_item->SetLabel(str(s_extract_selected));
  extract_sel_item->SetMessage(
      std::make_unique<BMessage>(msg_actions_extract_selected));
  extract_sel_item->SetShortcut('S', BModifier::Shift);
  extract_sel_item->SetEnabled(extract_sel_enabled);
}

BMenu* MainMenu::extract_paths_menu_accessor() const {
  return extract_paths_menu;
}

}  // namespace beezer_app
