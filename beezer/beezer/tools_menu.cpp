/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/tools_menu.hpp>

#include <beezer/lang_strings.hpp>

#include <String.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/Application.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

namespace {

void add_tool_items(BMenu* menu) {
  BString buf = str(s_file_splitter_title);
  buf << B_UTF8_ELLIPSIS;
  auto item = std::make_unique<BMenuItem>(
      buf.String(), std::make_unique<BMessage>(msg_tools_file_splitter));
  item->SetTarget(AppMessenger());
  menu->AddItem(std::move(item));

  buf = str(s_file_joiner_title);
  buf << B_UTF8_ELLIPSIS;
  item = std::make_unique<BMenuItem>(
      buf.String(), std::make_unique<BMessage>(msg_tools_file_joiner));
  item->SetTarget(AppMessenger());
  menu->AddItem(std::move(item));
}

}  // namespace

std::unique_ptr<BMenu> build_tools_menu() {
  auto menu = std::make_unique<BMenu>(str(s_tools));
  add_tool_items(menu.get());
  return menu;
}

std::unique_ptr<BPopUpMenu> build_tools_pop_up_menu() {
  auto menu = std::make_unique<BPopUpMenu>("", false, false);
  add_tool_items(menu.get());
  return menu;
}

}  // namespace beezer_app
