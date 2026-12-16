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
#include <libngui/widgets/column_list_view.hpp>

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace beezer {
class ListEntry;
}  // namespace beezer

namespace beezer_app {

// NewGUI port: the list of an archive's entries is NewGUI's ColumnListView
// (Haiku's version was built on the ColumnListView of Be's days). Its rows are
// ListEntry objects, a folder's entries are its subrows. The list keeps
// Beezer's way of working: the window hears of selection changes
// (msg_selection_changed with the count and the bytes), Enter and double clicks
// (msg_enter), Delete (msg_actions_delete) and gets the context menu with a
// secondary click; folders can have their entries selected along. What
// ColumnListView does itself (moving with the keys, expanding with left and
// right) it does as NewGUI does it. Dragging rows asks the window
// (set_drag_handler()), which extracts them and drags the files; files dropped
// on the rows go to the window as msg_add with the folder they are dropped in
// (kDropFolder).
class BeezerListView : public widgets::ColumnListView {
 public:
  BeezerListView(const char* name);

  // Inherited hooks
  void key_down(std::string_view bytes) override;
  void selection_changed() override;
  void item_invoked() override;
  bool initiate_drag(gfx::Point where, bool was_selected) override;
  void message_dropped(Message* message, gfx::Point where) override;

  // Additional hooks
  void add_columns();
  widgets::Column* column_for(std::int32_t field) const;
  void send_selection_message(bool send);
  void post_selection_message(std::int32_t count, std::int64_t bytes);
  void set_context_menu(widgets::PopUpMenu* menu);
  void set_drag_handler(std::function<bool(gfx::Point)> handler);
  void show_context_menu();

  std::vector<ListEntry*> selection() const;
  ListEntry* first_selected() const;
  ListEntry* superitem(const ListEntry* item) const;
  std::vector<ListEntry*> sub_items(ListEntry* super_item,
                                    bool recursive) const;
  std::vector<ListEntry*> all_entries() const;
  std::vector<ListEntry*> visible_entries() const;
  void select_sub_items(ListEntry* super_item);
  void deselect_sub_items(ListEntry* super_item);
  void select_sub_items_of_selection(bool select);
  void invert_selection();
  void select_all();
  void select_all_ex(bool super_items);
  void deselect_all();
  void toggle_all_super_items(bool expand);
  void toggle_selected_super_items(bool expand);
  std::int32_t selection_count() const;
  bool has_selection() const;
  void copy_to_clipboard(char column_separator);
  std::string field_text(ListEntry* entry, std::int32_t field) const;
  std::int32_t search(const Message* message, std::string& error_string);
  void get_state(Message& msg) const;
  void set_state(const Message* msg);

 private:
  void visible_rows(widgets::Row* parent,
                    std::vector<widgets::Row*>& rows) const;
  void all_rows(widgets::Row* parent, std::vector<widgets::Row*>& rows) const;
  // The rows under parent, depth first in the order of the list; only those
  // of expanded rows if expanded_only
  void rows_below(widgets::Row* parent, bool expanded_only,
                  std::vector<widgets::Row*>& rows) const;

  // Private members
  widgets::PopUpMenu* context_menu_{nullptr};
  bool send_selection_message_{true};
  std::array<widgets::Column*, 8> columns_{};
  std::function<bool(gfx::Point)> drag_handler_;
};

}  // namespace beezer_app
