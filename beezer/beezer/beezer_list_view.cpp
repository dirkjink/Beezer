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
#include <libngui/AppDefs.hpp>
#include <libngui/Bitmap.hpp>
#include <libngui/Clipboard.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/ColumnTypes.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/ListView.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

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
class NameColumn : public BStringColumn {
 public:
  using BStringColumn::BStringColumn;

  void DrawField(BField* field, BView* owner, DrawContext& context,
                 gfx::Rect rect, const gfx::Color& text_color) override {
    constexpr float side = 16;
    if (auto* named = dynamic_cast<ListEntryNameField*>(field);
        named != nullptr && named->icon() != nullptr) {
      const gfx::Rect pixels = named->icon()->Bounds();
      const float x = rect.x0 + 2;
      const float y = std::round(rect.y0 + ((rect.Height() - side) / 2));
      context.canvas.DrawImage(
          named->icon()->Image(),
          {.x0 = 0, .y0 = 0, .x1 = pixels.Width(), .y1 = pixels.Height()},
          {.x0 = x, .y0 = y, .x1 = x + side, .y1 = y + side});
    }
    rect.x0 += side + 2;
    BStringColumn::DrawField(field, owner, context, rect, text_color);
  }

  int CompareFields(BField* field1, BField* field2) override {
    auto* name1 = dynamic_cast<ListEntryNameField*>(field1);
    auto* name2 = dynamic_cast<ListEntryNameField*>(field2);
    if (name1 != nullptr && name2 != nullptr &&
        name1->is_folder() != name2->is_folder()) {
      return name1->is_folder() ? -1 : 1;
    }
    if (name1 != nullptr && name2 != nullptr) {
      return strcasecmp(name1->String().c_str(), name2->String().c_str());
    }
    return BStringColumn::CompareFields(field1, field2);
  }
};

// The compression ratio ("12.5%"), compared as a number
class RatioColumn : public BStringColumn {
 public:
  using BStringColumn::BStringColumn;

  int CompareFields(BField* field1, BField* field2) override {
    const auto* text1 = dynamic_cast<BStringField*>(field1);
    const auto* text2 = dynamic_cast<BStringField*>(field2);
    if (text1 == nullptr || text2 == nullptr) {
      return BStringColumn::CompareFields(field1, field2);
    }
    const double ratio1 = atof(text1->String().c_str());
    const double ratio2 = atof(text2->String().c_str());
    if (ratio1 < ratio2) {
      return -1;
    }
    return ratio1 > ratio2 ? 1 : 0;
  }
};

// Every row of the list is a ListEntry
ListEntry* as_entry(BRow* row) { return dynamic_cast<ListEntry*>(row); }

}  // namespace

BeezerListView::BeezerListView(const char* name)
    : BColumnListView(
          name,
          BViewFlag::WillDraw | BViewFlag::FrameEvents | BViewFlag::Navigable,
          BBorderStyle::None, true) {
  SetSelectionMode(BListViewType::MultipleSelection);

  // NewGUI port: a secondary click on the rows opens the context menu (Haiku's
  // version handled MouseDown() of the list itself, which NewGUI's
  // BColumnListView leaves to its own row view)
  ScrollView()->AddFilter(std::make_unique<BMessageFilter>(
      kMouseDown, [this](BMessage* message, BHandler**, BMessageFilter*) {
        if ((message->GetInt32("buttons", 1) & 2) == 0 ||
            context_menu_ == nullptr) {
          return BFilterResult::Dispatch;
        }

        gfx::Point where{};
        uint32 buttons = 0;
        ScrollView()->GetMouse(&where, &buttons);
        BRow* row = RowAt(where);
        if (row == nullptr) {
          return BFilterResult::Skip;
        }

        if (!row->IsSelected()) {
          BColumnListView::DeselectAll();
          AddToSelection(row);
        }
        show_context_menu();
        return BFilterResult::Skip;
      }));
}

BeezerListView::~BeezerListView() = default;

void BeezerListView::add_columns() {
  // The widths of Haiku's version; ratio, method and CRC a little wider for
  // NewGUI's font, which is wider than Haiku's 10 point font
  const float max_width = 10000;
  auto add = [this](std::unique_ptr<BColumn> column, int32 field) {
    columns_[static_cast<size_t>(field)] = column.get();
    AddColumn(std::move(column), field);
  };
  add(std::make_unique<NameColumn>(str(s_column_name), 166, 40, max_width,
                                   TruncationMode::End),
      field_name);
  add(std::make_unique<BSizeColumn>(str(s_column_size), 69, 20, max_width,
                                    BHorizontalAlignment::Right),
      field_size);
  add(std::make_unique<BSizeColumn>(str(s_column_packed), 69, 20, max_width,
                                    BHorizontalAlignment::Right),
      field_packed);
  add(std::make_unique<RatioColumn>(str(s_column_ratio), 55, 20, max_width,
                                    TruncationMode::End,
                                    BHorizontalAlignment::Right),
      field_ratio);
  add(std::make_unique<BStringColumn>(str(s_column_path), 120, 20, max_width),
      field_path);
  add(std::make_unique<BDateColumn>(str(s_column_date), 130, 20, max_width),
      field_date);
  add(std::make_unique<BStringColumn>(str(s_column_method), 70, 20, max_width),
      field_method);
  add(std::make_unique<BStringColumn>(str(s_column_crc), 75, 20, max_width),
      field_crc);

  SetSortColumn(columns_[field_name], false, true);
}

BColumn* BeezerListView::column_for(int32 field) const {
  return field >= 0 && field < 8 ? columns_[static_cast<size_t>(field)]
                                 : nullptr;
}

void BeezerListView::KeyDown(std::string_view bytes) {
  if (bytes.size() == 1 && bytes[0] == keys::kDelete) {
    if (has_selection() && Window() != nullptr) {
      (void)Window()->PostMessage(msg_actions_delete);
    }
    return;
  }

  BColumnListView::KeyDown(bytes);
}

void BeezerListView::ItemInvoked() {
  // Enter or a double click: a file is viewed; a folder is expanded, or has its
  // entries selected if it is (Haiku's version)
  ListEntry* item = as_entry(FocusRow());
  if (item == nullptr || Window() == nullptr) {
    return;
  }

  BMessage msg(msg_enter);
  if (item->is_super_item()) {
    if (!item->IsExpanded()) {
      ExpandOrCollapse(item, true);
      return;
    }
    (void)msg.AddBool(super_item_field, true);
    select_sub_items(item);
  }
  (void)Window()->PostMessage(msg);
}

bool BeezerListView::InitiateDrag(gfx::Point where, bool /*wasSelected*/) {
  // The window extracts the selection and starts the drag (Haiku's version
  // dragged a message that Tracker answered with the folder to extract to)
  return drag_handler_ ? drag_handler_(where) : false;
}

void BeezerListView::set_drag_handler(std::function<bool(gfx::Point)> handler) {
  drag_handler_ = std::move(handler);
}

void BeezerListView::MessageDropped(BMessage* message, gfx::Point where) {
  // Files dropped on the rows are added: in the folder dropped on, in the
  // folder of the file dropped on, at the top below the rows (Haiku's version
  // drew a line to show where)
  if (!message->HasString("paths") || Window() == nullptr) {
    return;
  }

  BString folder;
  if (ListEntry* entry = as_entry(RowAt(where))) {
    folder = entry->is_super_item() ? entry->full_path : entry->dir_path;
  }

  BMessage add(*message);
  add.what = msg_add;
  (void)add.SetString(drop_folder_field, folder.String());
  (void)Window()->PostMessage(add);
}

void BeezerListView::post_selection_message(int32 count, int64 bytes) {
  if (Window() == nullptr) {
    return;
  }

  BMessage msg(msg_selection_changed);
  (void)msg.AddInt32(count_field, count);
  (void)msg.AddInt64(bytes_field, bytes);
  (void)Window()->PostMessage(msg);
}

void BeezerListView::SelectionChanged() {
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

  BColumnListView::SelectionChanged();
}

void BeezerListView::send_selection_message(bool send) {
  send_selection_message_ = send;
}

void BeezerListView::set_context_menu(BPopUpMenu* menu) {
  context_menu_ = menu;
}

void BeezerListView::show_context_menu() {
  if (context_menu_ == nullptr || Window() == nullptr) {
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
  if (BMenuItem* view_item = context_menu_->FindItem(msg_actions_view)) {
    view_item->SetEnabled(enabler);
  }
  if (BMenuItem* open_with_item =
          context_menu_->FindItem(msg_actions_open_with)) {
    open_with_item->SetEnabled(enabler);
  }

  gfx::Point where{};
  uint32 buttons = 0;
  ScrollView()->GetMouse(&where, &buttons);
  const BMessenger window(Window());
  const BPopUpMenu::GoOptions options;
  (void)context_menu_->Go(
      ScrollView()->ConvertToScreen(where), options,
      [window](BMenuItem* selected_item) {
        if (selected_item != nullptr && selected_item->Message() != nullptr) {
          (void)window.SendMessage(*selected_item->Message());
        }
      });
}

void BeezerListView::visible_rows(BRow* parent,
                                  std::vector<BRow*>& rows) const {
  rows_below(parent, true, rows);
}

void BeezerListView::all_rows(BRow* parent, std::vector<BRow*>& rows) const {
  rows_below(parent, false, rows);
}

void BeezerListView::rows_below(BRow* parent, bool expanded_only,
                                std::vector<BRow*>& rows) const {
  // Depth first, in the order of the list: each row, then the rows under it;
  // the stack holds the rows whose children are being walked and the index of
  // the next child
  std::vector<std::pair<BRow*, int32>> stack{{parent, 0}};
  while (!stack.empty()) {
    auto& [node, next] = stack.back();
    if (next >= CountRows(node)) {
      stack.pop_back();
      continue;
    }
    BRow* row = RowAt(next++, node);
    rows.push_back(row);
    if (!expanded_only || row->IsExpanded()) {
      stack.emplace_back(row, 0);
    }
  }
}

std::vector<ListEntry*> BeezerListView::selection() const {
  // Selected rows are visible ones (collapsing a folder deselects its entries);
  // walking them once is linear, CurrentSelection(row) looks for the row each
  // time
  std::vector<BRow*> rows;
  visible_rows(nullptr, rows);
  std::vector<ListEntry*> selection;
  for (BRow* row : rows) {
    if (row->IsSelected()) {
      selection.push_back(as_entry(row));
    }
  }
  return selection;
}

ListEntry* BeezerListView::first_selected() const {
  return as_entry(CurrentSelection());
}

ListEntry* BeezerListView::superitem(const ListEntry* item) const {
  BRow* parent = nullptr;
  bool visible = false;
  if (item == nullptr || !FindParent(item, &parent, &visible)) {
    return nullptr;
  }
  return as_entry(parent);
}

std::vector<ListEntry*> BeezerListView::sub_items(ListEntry* super_item,
                                                  bool recursive) const {
  std::vector<BRow*> rows;
  if (recursive) {
    all_rows(super_item, rows);
  } else {
    for (int32 i = 0; i < CountRows(super_item); i++) {
      rows.push_back(RowAt(i, super_item));
    }
  }

  std::vector<ListEntry*> entries;
  entries.reserve(rows.size());
  for (BRow* row : rows) {
    entries.push_back(as_entry(row));
  }
  return entries;
}

std::vector<ListEntry*> BeezerListView::all_entries() const {
  std::vector<BRow*> rows;
  all_rows(nullptr, rows);
  std::vector<ListEntry*> entries;
  entries.reserve(rows.size());
  for (BRow* row : rows) {
    entries.push_back(as_entry(row));
  }
  return entries;
}

std::vector<ListEntry*> BeezerListView::visible_entries() const {
  std::vector<BRow*> rows;
  visible_rows(nullptr, rows);
  std::vector<ListEntry*> entries;
  entries.reserve(rows.size());
  for (BRow* row : rows) {
    entries.push_back(as_entry(row));
  }
  return entries;
}

void BeezerListView::select_sub_items(ListEntry* super_item) {
  // The visible entries below the folder (NewGUI selects visible rows only);
  // one message at the end
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<BRow*> rows;
  if (super_item->IsExpanded()) {
    visible_rows(super_item, rows);
  }
  bool selected = false;
  for (BRow* row : rows) {
    if (!row->IsSelected()) {
      AddToSelection(row);
      selected = true;
    }
  }
  send_selection_message_ = t;
  if (selected) {
    SelectionChanged();
  }
}

void BeezerListView::deselect_sub_items(ListEntry* super_item) {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<BRow*> rows;
  visible_rows(super_item, rows);
  for (BRow* row : rows) {
    Deselect(row);
  }
  send_selection_message_ = t;
  SelectionChanged();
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
  std::vector<BRow*> rows;
  visible_rows(nullptr, rows);
  int32 count = 0;
  int64 bytes = 0;
  for (BRow* row : rows) {
    if (row->IsSelected()) {
      Deselect(row);
    } else {
      AddToSelection(row);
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
  std::vector<BRow*> rows;
  visible_rows(nullptr, rows);
  int64 bytes = 0;
  for (BRow* row : rows) {
    bytes += as_entry(row)->m_length;
    AddToSelection(row);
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
  BColumnListView::DeselectAll();
  std::vector<BRow*> rows;
  visible_rows(nullptr, rows);
  for (BRow* row : rows) {
    if (as_entry(row)->is_super_item() == super_items) {
      AddToSelection(row);
    }
  }
  send_selection_message_ = t;
  SelectionChanged();
}

void BeezerListView::DeselectAll() {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  BColumnListView::DeselectAll();
  send_selection_message_ = t;
  SelectionChanged();
}

void BeezerListView::toggle_all_super_items(bool expand) {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  std::vector<BRow*> rows;
  all_rows(nullptr, rows);
  // Inner folders first when collapsing, so that each is collapsed while
  // visible
  if (!expand) {
    std::ranges::reverse(rows);
  }
  for (BRow* row : rows) {
    if (as_entry(row)->is_super_item()) {
      ExpandOrCollapse(row, expand);
    }
  }
  send_selection_message_ = t;
  SelectionChanged();
}

void BeezerListView::toggle_selected_super_items(bool expand) {
  const bool t = send_selection_message_;
  send_selection_message_ = false;
  for (ListEntry* item : selection()) {
    if (item->is_super_item()) {
      ExpandOrCollapse(item, expand);
    }
  }
  send_selection_message_ = t;
  SelectionChanged();
}

int32 BeezerListView::selection_count() const {
  return (int32)selection().size();
}

bool BeezerListView::has_selection() const {
  return CurrentSelection() != nullptr;
}

void BeezerListView::copy_to_clipboard(char column_separator) {
  // The fields of the visible columns of the selected rows, a line each
  BString buf;
  for (ListEntry* item : selection()) {
    for (int32 i = 0; i < CountColumns(); i++) {
      BColumn* column = ColumnAt(i);
      if (column == nullptr || !column->IsVisible()) {
        continue;
      }
      buf << field_text(item, column->LogicalFieldNum()).c_str();
      buf << column_separator;
    }
    buf << '\n';
  }

  if (buf.Length() == 0) {
    return;
  }

  BClipboard& clipboard = BClipboard::System();
  if (clipboard.Lock()) {
    (void)clipboard.Clear();
    if (BMessage* clip = clipboard.Data()) {
      (void)clip->AddData(
          "text/plain", BTypeCode::Mime,
          std::as_bytes(std::span(buf.String(), (size_t)buf.Length())));
      (void)clipboard.Commit();
    }
    clipboard.Unlock();
  }
}

std::string BeezerListView::field_text(ListEntry* entry,
                                       int32 field_index) const {
  // The text of a field as its column shows it
  BColumn* column = column_for(field_index);
  BField* field = entry->GetField(field_index);
  std::string text;
  if (column == nullptr || field == nullptr) {
    return text;
  }

  if (auto* string = dynamic_cast<BStringColumn*>(column)) {
    string->GetFieldText(field, &text);
  } else if (auto* size = dynamic_cast<BSizeColumn*>(column)) {
    size->GetFieldText(field, &text);
  } else if (auto* date = dynamic_cast<BDateColumn*>(column)) {
    date->GetFieldText(field, &text);
  }
  return text;
}

int32 BeezerListView::search(const BMessage* message,
                             std::string& error_string) {
  // Selects the entries whose field matches the expression of the search
  // window's message: in all entries (folders expanded), the visible ones or
  // the selection; returns how many matched, -1 with errorString for a wrong
  // regular expression
  const bool t = send_selection_message_;
  send_selection_message_ = false;

  auto expression_type =
      (RegExStringExpressionType)message->GetInt32(expr_type_field, kContains);
  std::string expression(message->GetString(expr_field, ""));
  int32 field = message->GetInt32(search_field_field, field_name);
  bool invert_selection = message->GetBool(invert_selection_field, false);
  bool ignore_case = message->GetBool(ignore_case_field, true);
  const bool add_to_selection = message->GetBool(add_to_selection_field, false);
  const bool search_selection = message->GetBool(search_selection_field, false);
  const bool all_files = message->GetBool(all_files_field, false);
  error_string.clear();

  if (expression_type == kRegexpMatch) {
    const RegExp reg_expr(expression.c_str());
    if (reg_expr.InitCheck() != B_OK) {
      error_string =
          reg_expr.ErrorString() != nullptr ? reg_expr.ErrorString() : "";
      send_selection_message_ = t;
      SelectionChanged();
      return -1;
    }
  }

  if (!add_to_selection && !search_selection) {
    BColumnListView::DeselectAll();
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
        AddToSelection(entry);
      }
    }
  } else {
    // Search through selection; addToSelection works as "Deselect unmatched
    // entries" here
    for (ListEntry* entry : selection()) {
      if (matches(entry) != 0) {
        found++;
      } else if (add_to_selection) {
        Deselect(entry);
      }
    }
  }

  if (BRow* first = CurrentSelection()) {
    ScrollTo(first);
  }

  // Restore selection message bool
  send_selection_message_ = t;
  SelectionChanged();
  return found;
}

void BeezerListView::get_state(BMessage& msg) const {
  // NewGUI port: NewGUI's BColumnListView keeps widths, visibility, order and
  // sorting itself
  SaveState(&msg);
}

void BeezerListView::set_state(const BMessage* msg) {
  if (msg != nullptr && !msg->IsEmpty()) {
    LoadState(*msg);
  }
}

}  // namespace beezer_app
