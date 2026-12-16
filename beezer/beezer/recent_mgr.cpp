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

#include <beezer/recent_mgr.hpp>

#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>

#include <Entry.h>
#include <Path.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <utility>

#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup(), strndup()

namespace beezer_app {

int32 RecentMgr::m_max_internal_count = 99;

RecentMgr::RecentMgr(int32 max_num_paths, Preferences* pref,
                     RecentItemType allowed_path_type, bool show_full_path)
    : prefs_(pref),
      show_full_path_(show_full_path),
      max_num_paths_(max_num_paths),
      command_(msg_recent_item),
      type_(allowed_path_type) {
  load_prefs();
}

RecentMgr::~RecentMgr() {
  save_prefs();
  while (paths_.CountItems() > 0) {
    free(paths_.RemoveItem((int32)0));
  }
}

void RecentMgr::set_max_paths(int32 max_num_paths) {
  max_num_paths_ = max_num_paths;
}

void RecentMgr::set_show_full_path(bool show_full_path) {
  show_full_path_ = show_full_path;
}

void RecentMgr::set_command(uint32 command) { command_ = command; }

void RecentMgr::add_path(const char* path) {
  const std::lock_guard<std::recursive_mutex> locker(lock_);

  // NewGUI port: removes every copy (Haiku's version skipped the item after a
  // removed one)
  for (int32 i = paths_.CountItems() - 1; i >= 0; i--) {
    const char* existing_path = static_cast<const char*>(paths_.ItemAtFast(i));
    if (strcmp(existing_path, path) == 0) {
      free(paths_.RemoveItem(i));
    }
  }

  // Clip away any paths that are more than m_maxInternalCount, we store
  // m_maxInternalCount paths maximum, and display "m_maxNumPaths" (see
  // fill_menu())
  while (paths_.CountItems() >= RecentMgr::m_max_internal_count) {
    free(paths_.RemoveItem(paths_.CountItems() - 1));
  }

  paths_.AddItem((void*)strdup(path), 0L);
}

void RecentMgr::remove_path(const char* path) {
  const std::lock_guard<std::recursive_mutex> locker(lock_);

  // NewGUI port: by the string (Haiku's version compared the pointer, which
  // never matched)
  for (int32 i = paths_.CountItems() - 1; i >= 0; i--) {
    if (strcmp(static_cast<const char*>(paths_.ItemAtFast(i)), path) == 0) {
      free(paths_.RemoveItem(i));
    }
  }
}

std::unique_ptr<widgets::Menu> RecentMgr::build_menu(
    const char* menu_name, const char* field_name,
    const Messenger& target_for_items) {
  auto recent_menu =
      std::make_unique<widgets::Menu>(menu_name != nullptr ? menu_name : "");
  fill_menu(recent_menu.get(), field_name, target_for_items);
  return recent_menu;
}

std::unique_ptr<widgets::PopUpMenu> RecentMgr::build_pop_up_menu(
    const char* menu_name, const char* field_name,
    const Messenger& target_for_items) {
  auto recent_menu = std::make_unique<widgets::PopUpMenu>(
      menu_name != nullptr ? menu_name : "", false, false);
  fill_menu(recent_menu.get(), field_name, target_for_items);
  return recent_menu;
}

void RecentMgr::update_menu(widgets::Menu* recent_menu, const char* field_name,
                            const Messenger& target_for_items) {
  // Non-destructive way to update an existing menu (without deleting because
  // for a Menu that is part of a MenuField, you cannot delete and re-assign a
  // new Menu to a MenuField because MenuField does not allow that, so this
  // can be used to remove all items from a menu, and update with new items
  recent_menu->remove_items(0, recent_menu->count_items());
  fill_menu(recent_menu, field_name, target_for_items);
}

void RecentMgr::fill_menu(widgets::Menu* menu, const char* field_name,
                          const Messenger& target) {
  const std::lock_guard<std::recursive_mutex> locker(lock_);

  // "menu" must be allocated before calling this function
  int32 added_count = 0L;
  for (int32 i = 0; i < paths_.CountItems(); i++) {
    if (added_count >= max_num_paths_ ||
        added_count >= RecentMgr::m_max_internal_count) {
      break;
    }

    const BPath path(static_cast<const char*>(paths_.ItemAtFast(i)));
    bool can_add_in_menu = true;

    // For a file item, the file MUST exist AND must be a file
    // For a folder item, either it must exist AND be a folder or it must not
    // exist
    const BEntry dummy_entry(path.Path(), true);
    if (dummy_entry.Exists()) {
      if ((type_ == rit_file && !dummy_entry.IsFile()) ||
          (type_ == rit_folder && !dummy_entry.IsDirectory())) {
        can_add_in_menu = false;
      }
    } else if (type_ !=
               rit_folder) {  // MainWindow will create folder if needed
      can_add_in_menu = false;
    }

    if (can_add_in_menu) {
      const char* display_path = path.Path();
      if (!show_full_path_) {
        display_path = path.Leaf();
      }

      auto target_message = std::make_unique<Message>(command_);
      (void)target_message->add_string(field_name, path.Path());
      menu->add_item(std::make_unique<widgets::MenuItem>(
          display_path, std::move(target_message)));
      added_count++;
    }
  }

  if (target.is_valid()) {
    menu->set_target_for_items(target);
  }
}

void RecentMgr::save_prefs() {
  // Save the recent path to preferences
  if (prefs_ == nullptr) {
    return;
  }

  const std::lock_guard<std::recursive_mutex> locker(lock_);
  prefs_->make_empty();
  for (int32 i = 0; i < paths_.CountItems(); i++) {
    if (i >= RecentMgr::m_max_internal_count) {
      break;
    }

    (void)prefs_->add_string(pf_recent_path,
                             static_cast<const char*>(paths_.ItemAtFast(i)));
  }

  prefs_->write_prefs();
}

void RecentMgr::load_prefs() {
  if (prefs_ == nullptr) {
    return;
  }

  const std::lock_guard<std::recursive_mutex> locker(lock_);
  for (int32 i = 0;; i++) {
    auto path = prefs_->find_string(pf_recent_path, i);
    if (!path) {
      break;
    }
    paths_.AddItem((void*)strndup(path->data(), path->size()));
  }
}

}  // namespace beezer_app
