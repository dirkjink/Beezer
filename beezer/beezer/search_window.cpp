/*
 * Copyright (c) 2012, Ramshankar (aka Teknomancer)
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

#include <beezer/search_window.hpp>

#include <beezer/RegExString/RegExString.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/group_view.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/group_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/radio_button.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

SearchWindow::SearchWindow(
    Messenger caller_window, const Message* load_message,
    const char* archive_name,
    const std::vector<std::pair<int32, std::string>>& columns)
    : Window(gfx::Rect{30, 30, 441, 313}, str(s_search_window_title),
             WindowLook::floating, WindowFeel::modal_subset,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      caller_window_(std::move(caller_window)) {
  (void)add_to_subset(caller_window_);

  // Get previous settings (assign default values - for the first time)
  std::string search_text;
  int32 expr_type = 2L;
  int32 field = -1;
  bool ignore_case = true;
  bool invert_search = false;
  bool add_to_selection = false;
  bool search_selection = false;
  bool all_files = false;
  bool persistent = false;
  std::optional<gfx::Rect> windowrect;
  if (load_message != nullptr) {
    search_text = load_message->get_string(expr_field, "");
    expr_type = load_message->get_int32(expr_type_field, expr_type);
    field = load_message->get_int32(search_field_field, field);
    ignore_case = load_message->get_bool(ignore_case_field, ignore_case);
    invert_search =
        load_message->get_bool(invert_selection_field, invert_search);
    add_to_selection =
        load_message->get_bool(add_to_selection_field, add_to_selection);
    search_selection =
        load_message->get_bool(search_selection_field, search_selection);
    all_files = load_message->get_bool(all_files_field, all_files);
    persistent = load_message->get_bool(persistent_field, persistent);
    if (auto rect = load_message->find_rect(window_rect_field)) {
      windowrect = *rect;
    }
  }
  if (expr_type < kStartsWith || expr_type > kRegexpMatch) {
    expr_type = kContains;
  }

  const SharedBitmap search_bmp =
      BitmapPool::load_app_vector("Img:SearchArchive", 32, 32);

  // Add icon view, make it hold the search picture
  auto search_bmp_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{0, 0, 32, 32}, "SearchWindow:searchBmpView", search_bmp);

  // Add the file name string view (align it vertically with the icon view)
  auto file_name_str = std::make_unique<widgets::Label>(
      "SearchWindow:FileNameView", archive_name);
  file_name_str->set_font(text::Font::bold());

  // The columns the archiver has information for - no point in searching the
  // others
  auto column_menu = std::make_unique<widgets::PopUpMenu>("");
  int32 marked = 0;
  for (const auto& [fieldIndex, title] : columns) {
    if (fieldIndex == field) {
      marked = (int32)fields_.size();
    }
    fields_.push_back(fieldIndex);
    column_menu->add_item(std::make_unique<widgets::MenuItem>(title, nullptr));
  }
  column_menu->set_label_from_marked(true);
  if (column_menu->count_items() > 0) {
    column_menu->item_at(marked)->set_marked(true);
  }
  auto column_field = std::make_unique<widgets::MenuField>(
      "SearchWindow:ColumnField", str(s_search_column), std::move(column_menu));
  column_field_ = column_field.get();

  // Setup the match type and the match type menu
  auto match_menu = std::make_unique<widgets::PopUpMenu>("");
  for (const char* label :
       {str(s_search_starts_with), str(s_search_ends_with),
        str(s_search_contains), str(s_search_wildcard_expression),
        str(s_search_regular_expression)}) {
    match_menu->add_item(std::make_unique<widgets::MenuItem>(label, nullptr));
  }
  match_menu->set_label_from_marked(true);
  match_menu->item_at(expr_type)->set_marked(true);
  auto match_field = std::make_unique<widgets::MenuField>(
      "SearchWindow:MatchField", "", std::move(match_menu));
  match_field_ = match_field.get();

  // Setup the 'search for' text control
  auto search_text_control = std::make_unique<widgets::TextField>(
      "SearchWindow:SearchTextControl", "", search_text, nullptr);
  search_text_control_ = search_text_control.get();
  search_text_control_->set_modification_message(
      std::make_unique<Message>(msg_search_text_modified));
  widgets::TextView* text_view = search_text_control_->text_view();

  // Disallow the below meta keys as they aren't valid search text characters
  for (const char key :
       {keys::escape, keys::insert, keys::tab, keys::function_key, keys::del,
        keys::page_up, keys::page_down, keys::home, keys::end}) {
    text_view->disallow_char(static_cast<unsigned char>(key));
  }

  // The scope: radio buttons in a group box
  auto all_entries_opt = std::make_unique<widgets::RadioButton>(
      "SearchWindow:AllEntriesOpt", str(s_search_all_entries),
      std::make_unique<Message>(msg_all_entries));
  all_entries_opt_ = all_entries_opt.get();
  auto visible_entries_opt = std::make_unique<widgets::RadioButton>(
      "SearchWindow:VisibleEntriesOpt", str(s_search_visible_entries),
      std::make_unique<Message>(msg_visible_entries));
  visible_entries_opt_ = visible_entries_opt.get();
  auto sel_entries_opt = std::make_unique<widgets::RadioButton>(
      "SearchWindow:SelectedEntriesOpt", str(s_search_selected_entries),
      std::make_unique<Message>(msg_selected_entries));
  sel_entries_opt_ = sel_entries_opt.get();
  if (search_selection) {
    sel_entries_opt_->set_value(widgets::control_on);
  } else if (all_files) {
    all_entries_opt_->set_value(widgets::control_on);
  } else {
    visible_entries_opt_->set_value(widgets::control_on);
  }

  auto scope_group =
      std::make_unique<layout::GroupView>(layout::Orientation::vertical, 0);
  layout::builder::Group<>(scope_group.get())
      .add(std::move(all_entries_opt))
      .add(std::move(visible_entries_opt))
      .add(std::move(sel_entries_opt))
      .set_insets(ui_margin, ui_margin, ui_margin, ui_margin);
  auto scope_box = std::make_unique<widgets::GroupBox>(
      "SearchWindow:ScopeBox", ViewFlag::will_draw | ViewFlag::frame_events,
      BorderStyle::fancy, std::move(scope_group));
  scope_box->set_label(str(s_search_search));

  // The options: check boxes in a group box
  auto add_to_sel_chk = std::make_unique<widgets::CheckBox>(
      "SearchWindow:AddSelChk", str(s_search_add_to_selection), nullptr);
  add_to_sel_chk_ = add_to_sel_chk.get();
  add_to_sel_chk_->set_value(add_to_selection ? widgets::control_on
                                              : widgets::control_off);
  auto ignore_case_chk = std::make_unique<widgets::CheckBox>(
      "SearchWindow:IgnoreCaseChk", str(s_search_ignore_case), nullptr);
  ignore_case_chk_ = ignore_case_chk.get();
  ignore_case_chk_->set_value(ignore_case ? widgets::control_on
                                          : widgets::control_off);
  auto invert_chk = std::make_unique<widgets::CheckBox>(
      "SearchWindow:InvertChk", str(s_search_invert), nullptr);
  invert_chk_ = invert_chk.get();
  invert_chk_->set_value(invert_search ? widgets::control_on
                                       : widgets::control_off);

  auto options_group =
      std::make_unique<layout::GroupView>(layout::Orientation::vertical, 0);
  layout::builder::Group<>(options_group.get())
      .add(std::move(add_to_sel_chk))
      .add(std::move(ignore_case_chk))
      .add(std::move(invert_chk))
      .set_insets(ui_margin, ui_margin, ui_margin, ui_margin);
  auto options_box = std::make_unique<widgets::GroupBox>(
      "SearchWindow:OptionsBox", ViewFlag::will_draw | ViewFlag::frame_events,
      BorderStyle::fancy, std::move(options_group));
  options_box->set_label(str(s_search_options));

  // The search button and whether the window stays after a search
  auto search_btn = std::make_unique<widgets::Button>(
      "SearchWindow:SearchBtn", str(s_search),
      std::make_unique<Message>(msg_search_clicked));
  search_btn_ = search_btn.get();
  search_btn_->set_enabled(!search_text.empty());
  auto persistent_chk = std::make_unique<widgets::CheckBox>(
      "SearchWindow:CloseChk", str(s_search_persistent), nullptr);
  persistent_chk_ = persistent_chk.get();
  persistent_chk_->set_value(persistent ? widgets::control_on
                                        : widgets::control_off);

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(search_bmp_view), 0)
      .add(std::move(file_name_str), 0)
      .add_glue()
      .set_insets(ui_margin, ui_margin, ui_margin, ui_margin)
      .end()
      .add_group(layout::Orientation::horizontal)
      .add(std::move(column_field))
      .add(std::move(match_field))
      .end()
      .add(std::move(search_text_control))
      .add_group(layout::Orientation::horizontal)
      .add(std::move(scope_box))
      .add(std::move(options_box))
      .end()
      .add_group(layout::Orientation::horizontal)
      .add(std::move(persistent_chk))
      .add(std::move(search_btn))
      .end()
      .set_insets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  set_default_button(search_btn_);
  if (sel_entries_opt_->value() == widgets::control_on) {
    (void)post_message(msg_selected_entries);
  }
  search_text_control_->make_focus(true);

  // Center window on-screen
  center_on_screen();

  // Move according to the previous position (if any)
  if (windowrect.has_value() && windowrect->x0 > 0) {
    move_to({windowrect->x0, windowrect->y0});
    resize_to(windowrect->width(), windowrect->height());
  }

  // Assign tooltips
  set_tool_tips();
}

SearchWindow::~SearchWindow() {
  // NewGUI port: the caller hears of the closing with the settings (Haiku's
  // Quit() told it)
  Message msg;
  get_settings(msg, msg_search_closed);
  (void)caller_window_.send_message(msg);
}

void SearchWindow::message_received(Message* message) {
  switch (message->what) {
    case msg_search_text_modified: {
      search_btn_->set_enabled(
          !search_text_control_->text_view()->text().empty());
      break;
    }

    case msg_all_entries:
    case msg_visible_entries: {
      if (add_to_sel_chk_->label() != str(s_search_add_to_selection)) {
        add_to_sel_chk_->set_tool_tip(str(s_search_add_to_selection_bh));
        add_to_sel_chk_->set_label(str(s_search_add_to_selection));
      }
      break;
    }

    case msg_selected_entries: {
      if (add_to_sel_chk_->label() !=
          str(s_search_deselect_unmatched_entries)) {
        add_to_sel_chk_->set_tool_tip(
            str(s_search_deselect_unmatched_entries_bh));
        add_to_sel_chk_->set_label(str(s_search_deselect_unmatched_entries));
      }
      break;
    }

    case msg_search_clicked: {
      if (search_text_control_->text_view()->text().empty()) {
        // Shouldn't really come here
        search_btn_->set_enabled(false);
        break;
      }

      Message msg;
      get_settings(msg, msg_search);
      (void)caller_window_.send_message(msg);
      if (!msg.get_bool(persistent_field, false)) {
        (void)post_message(msg_quit_requested);
      }
      break;
    }

    default:
      Window::message_received(message);
      break;
  }
}

int32 SearchWindow::expression_type() const {
  // Return the expression code from the menu field object m_matchField
  const int32 index = match_field_->menu()->find_marked_index();
  if (index < kStartsWith || index > kRegexpMatch) {
    return kNone;
  }

  return index;
}

int32 SearchWindow::field() const {
  // The field of the column that is selected in the m_columnField menu
  const int32 index = column_field_->menu()->find_marked_index();
  return index >= 0 && std::cmp_less(index, fields_.size())
             ? fields_[static_cast<size_t>(index)]
             : 0;
}

void SearchWindow::set_tool_tips() {
  all_entries_opt_->set_tool_tip(str(s_search_all_entries_bh));
  visible_entries_opt_->set_tool_tip(str(s_search_visible_entries_bh));
  sel_entries_opt_->set_tool_tip(str(s_search_selected_entries_bh));
  add_to_sel_chk_->set_tool_tip(str(s_search_add_to_selection_bh));
  ignore_case_chk_->set_tool_tip(str(s_search_ignore_case_bh));
  invert_chk_->set_tool_tip(str(s_search_invert_bh));
  search_text_control_->set_tool_tip(str(s_search_for_bh));
  match_field_->set_tool_tip(str(s_search_match_bh));
  column_field_->set_tool_tip(str(s_search_column_bh));
  persistent_chk_->set_tool_tip(str(s_search_persistent_bh));
}

void SearchWindow::get_settings(Message& msg, uint32 msgwhat) const {
  msg.what = msgwhat;
  (void)msg.add_int32(expr_type_field, expression_type());
  (void)msg.add_string(expr_field, search_text_control_->text_view()->text());
  (void)msg.add_int32(search_field_field, field());
  (void)msg.add_bool(ignore_case_field,
                     ignore_case_chk_->value() == widgets::control_on);
  (void)msg.add_bool(invert_selection_field,
                     invert_chk_->value() == widgets::control_on);
  (void)msg.add_bool(add_to_selection_field,
                     add_to_sel_chk_->value() == widgets::control_on);
  (void)msg.add_bool(search_selection_field,
                     sel_entries_opt_->value() == widgets::control_on);
  (void)msg.add_bool(all_files_field,
                     all_entries_opt_->value() == widgets::control_on);
  (void)msg.add_bool(persistent_field,
                     persistent_chk_->value() == widgets::control_on);
  (void)msg.add_rect(window_rect_field, frame());
}

}  // namespace beezer_app
