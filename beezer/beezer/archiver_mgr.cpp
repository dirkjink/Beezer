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

#include <beezer/archiver_mgr.hpp>

#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>

#include <Errors.h>
#include <List.h>
#include <SupportDefs.h>
#include <libbeezer/archiver.hpp>
#include <libbeezer/archivers.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <strings.h>

namespace beezer_app {

std::unique_ptr<widgets::PopUpMenu> build_archive_types_menu(
    const Messenger& target, BList* ark_extensions) {
  // target is where the message will be sent when an archive type is selected
  // from the menu
  auto ark_type_pop_up = std::make_unique<widgets::PopUpMenu>("");
  const BList ark_types = archivers_installed(ark_extensions);
  for (int32 i = 0; i < ark_types.CountItems(); i++) {
    auto click_msg = std::make_unique<Message>(msg_ark_type_selected);
    (void)click_msg->add_string(
        text_field, static_cast<const char*>(ark_extensions->ItemAtFast(i)));
    auto ark_type_item = std::make_unique<widgets::MenuItem>(
        static_cast<const char*>(ark_types.ItemAtFast(i)),
        std::move(click_msg));
    ark_type_item->set_target(target);
    ark_type_pop_up->add_item(std::move(ark_type_item));
    free(ark_types.ItemAtFast(i));
  }

  return ark_type_pop_up;
}

void show_archiver_errors(status_t result) {
  // Tells the user of the archive program the archiver did not find (NewGUI's
  // alerts do not wait)
  if (result == bzr_binary_missing) {
    (void)widgets::Alert::go(std::make_unique<widgets::Alert>(
        "error", str(s_binary_missing), str(s_ok), "", "",
        ButtonWidth::as_usual, widgets::ButtonSpacing::even,
        widgets::AlertType::stop));
  } else if (result == bzr_optional_binary_missing) {
    (void)widgets::Alert::go(std::make_unique<widgets::Alert>(
        "error", str(s_optional_binary_missing), str(s_ok), "", "",
        ButtonWidth::as_usual, widgets::ButtonSpacing::even,
        widgets::AlertType::info));
  }
}

void toggle_archiver_menu_item(const Archiver* archiver,
                               const Message* message) {
  const auto* source = static_cast<const widgets::MenuItem*>(
      message->get_pointer("source", nullptr));
  if (archiver == nullptr || archiver->settings_menu() == nullptr ||
      source == nullptr) {
    return;
  }

  std::vector<widgets::Menu*> menus = {archiver->settings_menu()};
  while (!menus.empty()) {
    widgets::Menu* menu = menus.back();
    menus.pop_back();
    for (int32 i = 0; i < menu->count_items(); i++) {
      widgets::MenuItem* item = menu->item_at(i);
      if (item->submenu() != nullptr) {
        menus.push_back(item->submenu());
      } else if (item == source && !menu->is_radio_mode()) {
        item->set_marked(!item->is_marked());
      }
    }
  }
}

Archiver* new_archiver(const char* name, bool popup_errors,
                       status_t* return_code) {
  Archiver* ark = archiver_for_type(name);
  if (ark == nullptr) {
    *return_code = B_ERROR;
    return ark;
  }

  const status_t result = ark->init_check();
  if (popup_errors) {
    show_archiver_errors(result);
  }

  *return_code = result;
  return ark;
}

std::vector<std::pair<std::string, std::string>>
archive_types_and_extensions() {
  std::vector<std::pair<std::string, std::string>> types;
  BList extensions;
  const BList names = archivers_installed(&extensions);
  for (int32 i = 0; i < names.CountItems(); i++) {
    types.emplace_back(static_cast<const char*>(names.ItemAtFast(i)),
                       static_cast<const char*>(extensions.ItemAtFast(i)));
    free(names.ItemAtFast(i));
    free(extensions.ItemAtFast(i));
  }

  return types;
}

std::string archive_type_for_new_name(std::string& name) {
  const std::vector<std::pair<std::string, std::string>> types =
      archive_types_and_extensions();
  if (types.empty()) {
    return {};
  }

  // The longest extension the name ends with (".tar.gz" before ".gz")
  const std::pair<std::string, std::string>* found = nullptr;
  for (const auto& type : types) {
    const std::string& extension = type.second;
    if (name.size() > extension.size() &&
        strcasecmp(name.c_str() + name.size() - extension.size(),
                   extension.c_str()) == 0 &&
        (found == nullptr || extension.size() > found->second.size())) {
      found = &type;
    }
  }
  if (found != nullptr) {
    return found->first;
  }

  // The default type, whose extension the name gets
  const std::string default_type(prefs_misc().get_string(pf_default_ark, ""));
  const std::pair<std::string, std::string>* chosen = &types.back();
  for (const auto& type : types) {
    if (type.first == default_type) {
      chosen = &type;
    }
  }
  name += chosen->second;
  return chosen->first;
}

}  // namespace beezer_app
