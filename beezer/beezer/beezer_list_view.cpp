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

#include <beezer/beezer_list_view.hpp>

#include <beezer/RegExString/RegExString.hpp>
#include <beezer/RegExString/RegExp.hpp>
#include <beezer/lang_strings.hpp>

#include <Errors.h>
#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/clipboard.hpp>
#include <libngui/gfx/bitmap.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <strings.h>

namespace beezer_app {

namespace {

// The name with the entry's icon before it; folders come before files when
// sorted by name, as in Haiku's version
class NameColumn : public widgets::StringColumn {
 public:
  using widgets::StringColumn::StringColumn;

  void draw_field(widgets::Field* field, View* owner,
                  look::DrawContext& context, gfx::Rect rect,
                  const gfx::Color& text_color) override {
    constexpr float side = 16;
    if (auto* named = dynamic_cast<ListEntryNameField*>(field);
        named != nullptr && named->icon() != nullptr) {
      const gfx::Rect pixels = named->icon()->bounds();
      const float x = rect.x0 + 2;
      const float y = std::round(rect.y0 + ((rect.height() - side) / 2));
      context.canvas.draw_image(named->icon()->image(),
                                {0, 0, pixels.width(), pixels.height()},
                                {x, y, x + side, y + side});
    }
    rect.x0 += side + 2;
    widgets::StringColumn::draw_field(field, owner, context, rect, text_color);
  }

  int compare_fields(const widgets::Field* field1,
                     const widgets::Field* field2) override {
    const auto* name1 = dynamic_cast<const ListEntryNameField*>(field1);
    const auto* name2 = dynamic_cast<const ListEntryNameField*>(field2);
    if (name1 != nullptr && name2 != nullptr &&
        name1->is_folder() != name2->is_folder()) {
      return name1->is_folder() ? -1 : 1;
    }
    if (name1 != nullptr && name2 != nullptr) {
      return strcasecmp(name1->string().c_str(), name2->string().c_str());
    }
    return widgets::StringColumn::compare_fields(field1, field2);
  }
};

// The compression ratio ("12.5%"), compared as a number
class RatioColumn : public widgets::StringColumn {
 public:
  using widgets::StringColumn::StringColumn;

  int compare_fields(const widgets::Field* field1,
                     const widgets::Field* field2) override {
    const auto* text1 = dynamic_cast<const widgets::StringField*>(field1);
    const auto* text2 = dynamic_cast<const widgets::StringField*>(field2);
    if (text1 == nullptr || text2 == nullptr) {
      return widgets::StringColumn::compare_fields(field1, field2);
    }
    const double ratio1 = atof(text1->string().c_str());
    const double ratio2 = atof(text2->string().c_str());
    if (ratio1 < ratio2) {
      return -1;
    }
    return ratio1 > ratio2 ? 1 : 0;
  }
};

// Every row of the list is a ListEntry
ListEntry* as_entry(widgets::Row* row) { return dynamic_cast<ListEntry*>(row); }

}  // namespace

BeezerListView::BeezerListView(const char* name)
    : widgets::ColumnListView(
          name,
          ViewFlag::will_draw | ViewFlag::frame_events | ViewFlag::navigable,
          BorderStyle::none, true) {
  set_selection_mode(widgets::ListViewType::multiple_selection);

  // NewGUI port: a secondary click on the rows opens the context menu (Haiku's
  // version handled MouseDown() of the list itself, which NewGUI's
  // ColumnListView leaves to its own row view)
  scroll_view()->add_filter(std::make_unique<MessageFilter>(
      msg_mouse_down, [this](Message* message, Handler**, MessageFilter*) {
        if ((message->get_int32("buttons", 1) & 2) == 0 ||
            context_menu_ == nullptr) {
          return FilterResult::dispatch;
        }

        gfx::Point where{};
        uint32 buttons = 0;
        scroll_view()->get_mouse(&where, &buttons);
        widgets::Row* row = row_at(where);
        if (row == nullptr) {
          return FilterResult::skip;
        }

        if (!row->is_selected()) {
          widgets::ColumnListView::deselect_all();
          add_to_selection(row);
        }
        show_context_menu();
        return FilterResult::skip;
      }));
}

void BeezerListView::add_columns() {
  // The widths of Haiku's version; ratio, method and CRC a little wider for
  // NewGUI's font, which is wider than Haiku's 10 point font
  const float max_width = 10000;
  auto add = [this](std::unique_ptr<widgets::Column> column, int32 field) {
    columns_[static_cast<size_t>(field)] = column.get();
    add_column(std::move(column), field);
  };
  add(std::make_unique<NameColumn>(str(s_column_name), 166, 40, max_width,
                                   text::TruncationMode::end),
      field_name);
  add(std::make_unique<widgets::SizeColumn>(str(s_column_size), 69, 20,
                                            max_width,
                                            layout::HorizontalAlignment::right),
      field_size);
  add(std::make_unique<widgets::SizeColumn>(str(s_column_packed), 69, 20,
                                            max_width,
                                            layout::HorizontalAlignment::right),
      field_packed);
  add(std::make_unique<RatioColumn>(str(s_column_ratio), 55, 20, max_width,
                                    text::TruncationMode::end,
                                    layout::HorizontalAlignment::right),
      field_ratio);
  add(std::make_unique<widgets::StringColumn>(str(s_column_path), 120, 20,
                                              max_width),
      field_path);
  add(std::make_unique<widgets::DateColumn>(str(s_column_date), 130, 20,
                                            max_width),
      field_date);
  add(std::make_unique<widgets::StringColumn>(str(s_column_method), 70, 20,
                                              max_width),
      field_method);
  add(std::make_unique<widgets::StringColumn>(str(s_column_crc), 75, 20,
                                              max_width),
      field_crc);

  set_sort_column(columns_[field_name], false, true);
}

widgets::Column* BeezerListView::column_for(int32 field) const {
  return field >= 0 && field < 8 ? columns_[static_cast<size_t>(field)]
                                 : nullptr;
}

void BeezerListView::key_down(std::string_view bytes) {
  if (bytes.size() == 1 && bytes[0] == keys::del) {
    if (has_selection() && window() != nullptr) {
      (void)window()->post_message(msg_actions_delete);
    }
    return;
  }

  widgets::ColumnListView::key_down(bytes);
}

void BeezerListView::item_invoked() {
  // Enter or a double click: a file is viewed; a folder is expanded, or has its
  // entries selected if it is (Haiku's version)
  ListEntry* item = as_entry(focus_row());
  if (item == nullptr || window() == nullptr) {
    return;
  }

  Message msg(msg_enter);
  if (item->is_super_item()) {
    if (!item->is_expanded()) {
      expand_or_collapse(item, true);
      return;
    }
    (void)msg.add_bool(super_item_field, true);
    select_sub_items(item);
  }
  (void)window()->post_message(msg);
}

bool BeezerListView::initiate_drag(gfx::Point where, bool /*wasSelected*/) {
  // The window extracts the selection and starts the drag (Haiku's version
  // dragged a message that Tracker answered with the folder to extract to)
  return drag_handler_ ? drag_handler_(where) : false;
}

void BeezerListView::set_drag_handler(std::function<bool(gfx::Point)> handler) {
  drag_handler_ = std::move(handler);
}

void BeezerListView::message_dropped(Message* message, gfx::Point where) {
  // Files dropped on the rows are added: in the folder dropped on, in the
  // folder of the file dropped on, at the top below the rows (Haiku's version
  // drew a line to show where)
  if (!message->has_string("paths") || window() == nullptr) {
    return;
  }

  BString folder;
  if (ListEntry* entry = as_entry(row_at(where))) {
    folder = entry->is_super_item() ? entry->full_path : entry->dir_path;
  }

  Message add(*message);
  add.what = msg_add;
  (void)add.set_string(drop_folder_field, folder.String());
  (void)window()->post_message(add);
}

void BeezerListView::post_selection_message(int32 count, int64 bytes) {
  if (window() == nullptr) {
    return;
  }

  Message msg(msg_selection_changed);
  (void)msg.add_int32(count_field, count);
  (void)msg.add_int64(bytes_field, bytes);
  (void)window()->post_message(msg);
}

void BeezerListView::selection_changed() {
  // Notify our parent window about changes with the selection
  if (send_selection_message_) {
    int32 count = 0;
    int64 bytes = 0;
    for (ListEntry* entry : selection()) {
      count++;
      bytes += entry->m_length;
    }
    post_selection_message(count, bytes);
  }

  widgets::ColumnListView::selection_changed();
}

void BeezerListView::send_selection_message(bool send) {
  send_selection_message_ = send;
}

void BeezerListView::set_context_menu(widgets::PopUpMenu* menu) {
  context_menu_ = menu;
}

void BeezerListView::show_context_menu() {
  if (context_menu_ == nullptr || window() == nullptr) {
    return;
  }

  // "View" and "Open with" only when a file is selected, even one
  bool enabler = false;
  for (ListEntry* item : selection()) {
    if (!item->is_super_item()) {
      enabler = true;
      break;
    }
  }
  if (widgets::MenuItem* view_item =
          context_menu_->find_item(msg_actions_view)) {
    view_item->set_enabled(enabler);
  }
  if (widgets::MenuItem* open_with_item =
          context_menu_->find_item(msg_actions_open_with)) {
    open_with_item->set_enabled(enabler);
  }

  gfx::Point where{};
  uint32 buttons = 0;
  scroll_view()->get_mouse(&where, &buttons);
  const Messenger target(window());
  const widgets::PopUpMenu::GoOptions options;
  (void)context_menu_->go(
      scroll_view()->convert_to_screen(where), options,
      [target](widgets::MenuItem* selected_item) {
        if (selected_item != nullptr && selected_item->message() != nullptr) {
          (void)target.send_message(*selected_item->message());
        }
      });
}

void BeezerListView::visible_rows(widgets::Row* parent,
                                  std::vector<widgets::Row*>& rows) const {
  rows_below(parent, true, rows);
}

void BeezerListView::all_rows(widgets::Row* parent,
                              std::vector<widgets::Row*>& rows) const {
  rows_below(parent, false, rows);
}

void BeezerListView::rows_below(widgets::Row* parent, bool expanded_only,
                                std::vector<widgets::Row*>& rows) const {
  // Depth first, in the order of the list: each row, then the rows under it;
  // the stack holds the rows whose children are being walked and the index of
  // the next child
  std::vector<std::pair<widgets::Row*, int32>> stack{{parent, 0}};
  while (!stack.empty()) {
    auto& [node, next] = stack.back();
    if (next >= count_rows(node)) {
      stack.pop_back();
      continue;
    }
    widgets::Row* row = row_at(next++, node);
    rows.push_back(row);
    if (!expanded_only || row->is_expanded()) {
      stack.emplace_back(row, 0);
    }
  }
}

std::vector<ListEntry*> BeezerListView::selection() const {
  // Selected rows are visible ones (collapsing a folder deselects its entries);
  // walking them once is linear, CurrentSelection(row) looks for the row each
  // time
  std::vector<widgets::Row*> rows;
  visible_rows(nullptr, rows);
  std::vector<ListEntry*> selection;
  for (widgets::Row* row : rows) {
    if (row->is_selected()) {
      selection.push_back(as_entry(row));
    }
  }
  return selection;
}

ListEntry* BeezerListView::first_selected() const {
  return as_entry(current_selection());
}

ListEntry* BeezerListView::superitem(const ListEntry* item) const {
  widgets::Row* parent = nullptr;
  bool visible = false;
  if (item == nullptr || !find_parent(item, &parent, &visible)) {
    return nullptr;
  }
  return as_entry(parent);
}

std::vector<ListEntry*> BeezerListView::sub_items(ListEntry* super_item,
                                                  bool recursive) const {
  std::vector<widgets::Row*> rows;
  if (recursive) {
    all_rows(super_item, rows);
  } else {
    for (int32 i = 0; i < count_rows(super_item); i++) {
      rows.push_back(row_at(i, super_item));
    }
  }

  std::vector<ListEntry*> entries;
  entries.reserve(rows.size());
  for (widgets::Row* row : rows) {
    entries.push_back(as_entry(row));
  }
  return entries;
}

std::vector<ListEntry*> BeezerListView::all_entries() const {
  std::vector<widgets::Row*> rows;
  all_rows(nullptr, rows);
  std::vector<ListEntry*> entries;
  entries.reserve(rows.size());
  for (widgets::Row* row : rows) {
    entries.push_back(as_entry(row));
  }
  return entries;
}

std::vector<ListEntry*> BeezerListView::visible_entries() const {
  std::vector<widgets::Row*> rows;
  visible_rows(nullptr, rows);
  std::vector<ListEntry*> entries;
  entries.reserve(rows.size());
  for (widgets::Row* row : rows) {
    entries.push_back(as_entry(row));
  }
  return entries;
}

void BeezerListView::select_sub_items(ListEntry* super_item) {
  // The visible entries below the folder (NewGUI selects visible rows only);
  // one message at the end
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<widgets::Row*> rows;
  if (super_item->is_expanded()) {
    visible_rows(super_item, rows);
  }
  bool selected = false;
  for (widgets::Row* row : rows) {
    if (!row->is_selected()) {
      add_to_selection(row);
      selected = true;
    }
  }
  send_selection_message_ = t;
  if (selected) {
    selection_changed();
  }
}

void BeezerListView::deselect_sub_items(ListEntry* super_item) {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<widgets::Row*> rows;
  visible_rows(super_item, rows);
  for (widgets::Row* row : rows) {
    deselect(row);
  }
  send_selection_message_ = t;
  selection_changed();
}

void BeezerListView::select_sub_items_of_selection(bool select) {
  for (ListEntry* item : selection()) {
    if (!item->is_super_item()) {
      continue;
    }
    if (select) {
      select_sub_items(item);
    } else {
      deselect_sub_items(item);
    }
  }
}

void BeezerListView::invert_selection() {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<widgets::Row*> rows;
  visible_rows(nullptr, rows);
  int32 count = 0;
  int64 bytes = 0;
  for (widgets::Row* row : rows) {
    if (row->is_selected()) {
      deselect(row);
    } else {
      add_to_selection(row);
      count++;
      bytes += as_entry(row)->m_length;
    }
  }
  send_selection_message_ = t;
  if (send_selection_message_) {
    post_selection_message(count, bytes);
  }
}

void BeezerListView::select_all() {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<widgets::Row*> rows;
  visible_rows(nullptr, rows);
  int64 bytes = 0;
  for (widgets::Row* row : rows) {
    bytes += as_entry(row)->m_length;
    add_to_selection(row);
  }
  send_selection_message_ = t;
  if (send_selection_message_) {
    post_selection_message((int32)rows.size(), bytes);
  }
}

void BeezerListView::select_all_ex(bool super_items) {
  // Only folders (superItems) or only files
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  widgets::ColumnListView::deselect_all();
  std::vector<widgets::Row*> rows;
  visible_rows(nullptr, rows);
  for (widgets::Row* row : rows) {
    if (as_entry(row)->is_super_item() == super_items) {
      add_to_selection(row);
    }
  }
  send_selection_message_ = t;
  selection_changed();
}

void BeezerListView::deselect_all() {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  widgets::ColumnListView::deselect_all();
  send_selection_message_ = t;
  selection_changed();
}

void BeezerListView::toggle_all_super_items(bool expand) {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<widgets::Row*> rows;
  all_rows(nullptr, rows);
  // Inner folders first when collapsing, so that each is collapsed while
  // visible
  if (!expand) {
    std::ranges::reverse(rows);
  }
  for (widgets::Row* row : rows) {
    if (as_entry(row)->is_super_item()) {
      expand_or_collapse(row, expand);
    }
  }
  send_selection_message_ = t;
  selection_changed();
}

void BeezerListView::toggle_selected_super_items(bool expand) {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  for (ListEntry* item : selection()) {
    if (item->is_super_item()) {
      expand_or_collapse(item, expand);
    }
  }
  send_selection_message_ = t;
  selection_changed();
}

int32 BeezerListView::selection_count() const {
  return (int32)selection().size();
}

bool BeezerListView::has_selection() const {
  return current_selection() != nullptr;
}

void BeezerListView::copy_to_clipboard(char column_separator) {
  // The fields of the visible columns of the selected rows, a line each
  BString buf;
  for (ListEntry* item : selection()) {
    for (int32 i = 0; i < count_columns(); i++) {
      widgets::Column* column = column_at(i);
      if (column == nullptr || !column->is_visible()) {
        continue;
      }
      buf << field_text(item, column->logical_field_num()).c_str();
      buf << column_separator;
    }
    buf << '\n';
  }

  if (buf.Length() == 0) {
    return;
  }

  Clipboard& clipboard = Clipboard::system();
  if (clipboard.lock()) {
    (void)clipboard.clear();
    if (Message* clip = clipboard.data()) {
      (void)clip->add_data(
          "text/plain", TypeCode::mime,
          std::as_bytes(std::span(buf.String(), (size_t)buf.Length())));
      (void)clipboard.commit();
    }
    clipboard.unlock();
  }
}

std::string BeezerListView::field_text(ListEntry* entry,
                                       int32 field_index) const {
  // The text of a field as its column shows it
  widgets::Column* column = column_for(field_index);
  widgets::Field* field = entry->get_field(field_index);
  std::string text;
  if (column == nullptr || field == nullptr) {
    return text;
  }

  if (auto* string = dynamic_cast<widgets::StringColumn*>(column)) {
    string->get_field_text(field, &text);
  } else if (auto* size = dynamic_cast<widgets::SizeColumn*>(column)) {
    size->get_field_text(field, &text);
  } else if (auto* date = dynamic_cast<widgets::DateColumn*>(column)) {
    date->get_field_text(field, &text);
  }
  return text;
}

int32 BeezerListView::search(const Message* message,
                             std::string& error_string) {
  // Selects the entries whose field matches the expression of the search
  // window's message: in all entries (folders expanded), the visible ones or
  // the selection; returns how many matched, -1 with errorString for a wrong
  // regular expression
  const bool t = send_selection_message_;
  send_selection_message_ = false;

  auto expression_type =
      (RegExStringExpressionType)message->get_int32(expr_type_field, kContains);
  std::string expression(message->get_string(expr_field, ""));
  int32 field = message->get_int32(search_field_field, field_name);
  bool invert_selection = message->get_bool(invert_selection_field, false);
  bool ignore_case = message->get_bool(ignore_case_field, true);
  const bool add_to_existing = message->get_bool(add_to_selection_field, false);
  const bool search_selection =
      message->get_bool(search_selection_field, false);
  const bool all_files = message->get_bool(all_files_field, false);
  error_string.clear();

  if (expression_type == kRegexpMatch) {
    const RegExp reg_expr(expression.c_str());
    if (reg_expr.InitCheck() != B_OK) {
      error_string =
          reg_expr.ErrorString() != nullptr ? reg_expr.ErrorString() : "";
      send_selection_message_ = t;
      selection_changed();
      return -1;
    }
  }

  if (!add_to_existing && !search_selection) {
    widgets::ColumnListView::deselect_all();
  }

  // All entries: the folders are expanded first (NewGUI keeps the selection
  // when expanding)
  if (all_files && !search_selection) {
    toggle_all_super_items(true);
  }

  auto matches = [&](ListEntry* entry) {
    const RegExString text(field_text(entry, field).c_str());
    return text.Matches(expression.c_str(), !ignore_case, expression_type) ^
           invert_selection;
  };

  int32 found = 0L;
  if (!search_selection) {
    for (ListEntry* entry : visible_entries()) {
      if (matches(entry) != 0) {
        found++;
        add_to_selection(entry);
      }
    }
  } else {
    // Search through selection; addToSelection works as "Deselect unmatched
    // entries" here
    for (ListEntry* entry : selection()) {
      if (matches(entry) != 0) {
        found++;
      } else if (add_to_existing) {
        deselect(entry);
      }
    }
  }

  if (widgets::Row* first = current_selection()) {
    scroll_to(first);
  }

  // Restore selection message bool
  send_selection_message_ = t;
  selection_changed();
  return found;
}

void BeezerListView::get_state(Message& msg) const {
  // NewGUI port: NewGUI's ColumnListView keeps widths, visibility, order and
  // sorting itself
  save_state(&msg);
}

void BeezerListView::set_state(const Message* msg) {
  if (msg != nullptr && !msg->is_empty()) {
    load_state(*msg);
  }
}

}  // namespace beezer_app
