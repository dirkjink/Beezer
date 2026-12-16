/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#include <List.h>
#include <libbeezer/newgui.hpp>
#include <libngui/messenger.hpp>

#include <memory>
#include <mutex>

namespace beezer_app {

class Preferences;

enum RecentItemType {
  rit_file,
  rit_folder,
  rit_any,
};

// NewGUI port: the menus' items carry their path as a string in the field the
// caller names
// ("refs" as before; Haiku's version flattened a BPath into it) and go to a
// messenger (the application has no Handler a window could name). NewGUI's
// menus own their items, so the menus come as std::unique_ptr. A mutex takes
// the place of the BLocker.

class RecentMgr {
 public:
  RecentMgr(int32 max_num_paths, Preferences* pref,
            RecentItemType allowed_path_type, bool show_full_path);
  ~RecentMgr();
  RecentMgr(const RecentMgr&) = delete;
  RecentMgr& operator=(const RecentMgr&) = delete;
  RecentMgr(RecentMgr&&) = delete;
  RecentMgr& operator=(RecentMgr&&) = delete;

  // Public hooks
  void add_path(const char* path);
  void remove_path(const char* path);
  void save_prefs();
  void load_prefs();
  void set_command(uint32 command);
  void set_max_paths(int32 max_num_paths);
  void set_show_full_path(bool show_full_path);
  std::unique_ptr<widgets::Menu> build_menu(const char* menu_name,
                                            const char* field_name,
                                            const Messenger& target_for_items);
  std::unique_ptr<widgets::PopUpMenu> build_pop_up_menu(
      const char* menu_name, const char* field_name,
      const Messenger& target_for_items);
  void update_menu(widgets::Menu* recent_menu, const char* field_name,
                   const Messenger& target_for_items);

 private:
  // Private hooks
  void fill_menu(widgets::Menu* menu, const char* field_name,
                 const Messenger& target_for_items);

  // Static members
  static int32 m_max_internal_count;

  // Private members
  Preferences* prefs_;
  BList paths_;
  bool show_full_path_;
  int32 max_num_paths_;
  uint32 command_;
  RecentItemType type_;
  std::recursive_mutex lock_;
};

}  // namespace beezer_app
