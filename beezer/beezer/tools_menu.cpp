/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/tools_menu.hpp>

#include <beezer/lang_strings.hpp>

#include <String.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/application.hpp>
#include <libngui/message.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <memory>
#include <utility>

namespace beezer_app {

namespace {

void add_tool_items(widgets::Menu* menu) {
  BString buf = str(s_file_splitter_title);
  buf << utf8_ellipsis;
  auto item = std::make_unique<widgets::MenuItem>(
      buf.String(), std::make_unique<Message>(msg_tools_file_splitter));
  item->set_target(app_messenger());
  menu->add_item(std::move(item));

  buf = str(s_file_joiner_title);
  buf << utf8_ellipsis;
  item = std::make_unique<widgets::MenuItem>(
      buf.String(), std::make_unique<Message>(msg_tools_file_joiner));
  item->set_target(app_messenger());
  menu->add_item(std::move(item));
}

}  // namespace

std::unique_ptr<widgets::Menu> build_tools_menu() {
  auto menu = std::make_unique<widgets::Menu>(str(s_tools));
  add_tool_items(menu.get());
  return menu;
}

std::unique_ptr<widgets::PopUpMenu> build_tools_pop_up_menu() {
  auto menu = std::make_unique<widgets::PopUpMenu>("", false, false);
  add_tool_items(menu.get());
  return menu;
}

}  // namespace beezer_app
