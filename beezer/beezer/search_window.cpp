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
#include <libngui/AppDefs.hpp>
#include <libngui/Box.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Control.hpp>
#include <libngui/Font.hpp>
#include <libngui/GroupView.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

SearchWindow::SearchWindow(
    BMessenger caller_window, const BMessage* load_message,
    const char* archive_name,
    const std::vector<std::pair<int32, std::string>>& columns)
    : BWindow(gfx::Rect{.x0 = 30, .y0 = 30, .x1 = 441, .y1 = 313},
              str(s_search_window_title), BWindowLook::Floating,
              BWindowFeel::ModalSubset,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      caller_window_(std::move(caller_window)) {
  (void)AddToSubset(caller_window_);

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
    search_text = load_message->GetString(expr_field, "");
    expr_type = load_message->GetInt32(expr_type_field, expr_type);
    field = load_message->GetInt32(search_field_field, field);
    ignore_case = load_message->GetBool(ignore_case_field, ignore_case);
    invert_search =
        load_message->GetBool(invert_selection_field, invert_search);
    add_to_selection =
        load_message->GetBool(add_to_selection_field, add_to_selection);
    search_selection =
        load_message->GetBool(search_selection_field, search_selection);
    all_files = load_message->GetBool(all_files_field, all_files);
    persistent = load_message->GetBool(persistent_field, persistent);
    if (auto rect = load_message->FindRect(window_rect_field)) {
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
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 32, .y1 = 32},
      "SearchWindow:searchBmpView", search_bmp);

  // Add the file name string view (align it vertically with the icon view)
  auto file_name_str =
      std::make_unique<BStringView>("SearchWindow:FileNameView", archive_name);
  file_name_str->SetFont(BFont::Bold());

  // The columns the archiver has information for - no point in searching the
  // others
  auto column_menu = std::make_unique<BPopUpMenu>("");
  int32 marked = 0;
  for (const auto& [fieldIndex, title] : columns) {
    if (fieldIndex == field) {
      marked = (int32)fields_.size();
    }
    fields_.push_back(fieldIndex);
    column_menu->AddItem(std::make_unique<BMenuItem>(title, nullptr));
  }
  column_menu->SetLabelFromMarked(true);
  if (column_menu->CountItems() > 0) {
    column_menu->ItemAt(marked)->SetMarked(true);
  }
  auto column_field = std::make_unique<BMenuField>(
      "SearchWindow:ColumnField", str(s_search_column), std::move(column_menu));
  column_field_ = column_field.get();

  // Setup the match type and the match type menu
  auto match_menu = std::make_unique<BPopUpMenu>("");
  for (const char* label :
       {str(s_search_starts_with), str(s_search_ends_with),
        str(s_search_contains), str(s_search_wildcard_expression),
        str(s_search_regular_expression)}) {
    match_menu->AddItem(std::make_unique<BMenuItem>(label, nullptr));
  }
  match_menu->SetLabelFromMarked(true);
  match_menu->ItemAt(expr_type)->SetMarked(true);
  auto match_field = std::make_unique<BMenuField>("SearchWindow:MatchField", "",
                                                  std::move(match_menu));
  match_field_ = match_field.get();

  // Setup the 'search for' text control
  auto search_text_control = std::make_unique<BTextControl>(
      "SearchWindow:SearchTextControl", "", search_text, nullptr);
  search_text_control_ = search_text_control.get();
  search_text_control_->SetModificationMessage(
      std::make_unique<BMessage>(msg_search_text_modified));
  BTextView* text_view = search_text_control_->TextView();

  // Disallow the below meta keys as they aren't valid search text characters
  for (const char key : {keys::kEscape, keys::kInsert, keys::kTab,
                         keys::kFunctionKey, keys::kDelete, keys::kPageUp,
                         keys::kPageDown, keys::kHome, keys::kEnd}) {
    text_view->DisallowChar(static_cast<unsigned char>(key));
  }

  // The scope: radio buttons in a group box
  auto all_entries_opt = std::make_unique<BRadioButton>(
      "SearchWindow:AllEntriesOpt", str(s_search_all_entries),
      std::make_unique<BMessage>(msg_all_entries));
  all_entries_opt_ = all_entries_opt.get();
  auto visible_entries_opt = std::make_unique<BRadioButton>(
      "SearchWindow:VisibleEntriesOpt", str(s_search_visible_entries),
      std::make_unique<BMessage>(msg_visible_entries));
  visible_entries_opt_ = visible_entries_opt.get();
  auto sel_entries_opt = std::make_unique<BRadioButton>(
      "SearchWindow:SelectedEntriesOpt", str(s_search_selected_entries),
      std::make_unique<BMessage>(msg_selected_entries));
  sel_entries_opt_ = sel_entries_opt.get();
  if (search_selection) {
    sel_entries_opt_->SetValue(kControlOn);
  } else if (all_files) {
    all_entries_opt_->SetValue(kControlOn);
  } else {
    visible_entries_opt_->SetValue(kControlOn);
  }

  auto scope_group = std::make_unique<BGroupView>(BOrientation::Vertical, 0);
  BLayoutBuilder::Group<>(scope_group.get())
      .Add(std::move(all_entries_opt))
      .Add(std::move(visible_entries_opt))
      .Add(std::move(sel_entries_opt))
      .SetInsets(ui_margin, ui_margin, ui_margin, ui_margin);
  auto scope_box = std::make_unique<BBox>(
      "SearchWindow:ScopeBox", BViewFlag::WillDraw | BViewFlag::FrameEvents,
      BBorderStyle::Fancy, std::move(scope_group));
  scope_box->SetLabel(str(s_search_search));

  // The options: check boxes in a group box
  auto add_to_sel_chk = std::make_unique<BCheckBox>(
      "SearchWindow:AddSelChk", str(s_search_add_to_selection), nullptr);
  add_to_sel_chk_ = add_to_sel_chk.get();
  add_to_sel_chk_->SetValue(add_to_selection ? kControlOn : kControlOff);
  auto ignore_case_chk = std::make_unique<BCheckBox>(
      "SearchWindow:IgnoreCaseChk", str(s_search_ignore_case), nullptr);
  ignore_case_chk_ = ignore_case_chk.get();
  ignore_case_chk_->SetValue(ignore_case ? kControlOn : kControlOff);
  auto invert_chk = std::make_unique<BCheckBox>("SearchWindow:InvertChk",
                                                str(s_search_invert), nullptr);
  invert_chk_ = invert_chk.get();
  invert_chk_->SetValue(invert_search ? kControlOn : kControlOff);

  auto options_group = std::make_unique<BGroupView>(BOrientation::Vertical, 0);
  BLayoutBuilder::Group<>(options_group.get())
      .Add(std::move(add_to_sel_chk))
      .Add(std::move(ignore_case_chk))
      .Add(std::move(invert_chk))
      .SetInsets(ui_margin, ui_margin, ui_margin, ui_margin);
  auto options_box = std::make_unique<BBox>(
      "SearchWindow:OptionsBox", BViewFlag::WillDraw | BViewFlag::FrameEvents,
      BBorderStyle::Fancy, std::move(options_group));
  options_box->SetLabel(str(s_search_options));

  // The search button and whether the window stays after a search
  auto search_btn =
      std::make_unique<BButton>("SearchWindow:SearchBtn", str(s_search),
                                std::make_unique<BMessage>(msg_search_clicked));
  search_btn_ = search_btn.get();
  search_btn_->SetEnabled(!search_text.empty());
  auto persistent_chk = std::make_unique<BCheckBox>(
      "SearchWindow:CloseChk", str(s_search_persistent), nullptr);
  persistent_chk_ = persistent_chk.get();
  persistent_chk_->SetValue(persistent ? kControlOn : kControlOff);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(search_bmp_view), 0)
      .Add(std::move(file_name_str), 0)
      .AddGlue()
      .SetInsets(ui_margin, ui_margin, ui_margin, ui_margin)
      .End()
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(column_field))
      .Add(std::move(match_field))
      .End()
      .Add(std::move(search_text_control))
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(scope_box))
      .Add(std::move(options_box))
      .End()
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(persistent_chk))
      .Add(std::move(search_btn))
      .End()
      .SetInsets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  SetDefaultButton(search_btn_);
  if (sel_entries_opt_->Value() == kControlOn) {
    PostMessage(msg_selected_entries);
  }
  search_text_control_->MakeFocus(true);

  // Center window on-screen
  CenterOnScreen();

  // Move according to the previous position (if any)
  if (windowrect.has_value() && windowrect->x0 > 0) {
    MoveTo({.x = windowrect->x0, .y = windowrect->y0});
    ResizeTo(windowrect->Width(), windowrect->Height());
  }

  // Assign tooltips
  set_tool_tips();
}

SearchWindow::~SearchWindow() {
  // NewGUI port: the caller hears of the closing with the settings (Haiku's
  // Quit() told it)
  BMessage msg;
  get_settings(msg, msg_search_closed);
  (void)caller_window_.SendMessage(msg);
}

void SearchWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case msg_search_text_modified: {
      search_btn_->SetEnabled(
          !search_text_control_->TextView()->Text().empty());
      break;
    }

    case msg_all_entries:
    case msg_visible_entries: {
      if (add_to_sel_chk_->Label() != str(s_search_add_to_selection)) {
        add_to_sel_chk_->SetToolTip(str(s_search_add_to_selection_bh));
        add_to_sel_chk_->SetLabel(str(s_search_add_to_selection));
      }
      break;
    }

    case msg_selected_entries: {
      if (add_to_sel_chk_->Label() !=
          str(s_search_deselect_unmatched_entries)) {
        add_to_sel_chk_->SetToolTip(
            str(s_search_deselect_unmatched_entries_bh));
        add_to_sel_chk_->SetLabel(str(s_search_deselect_unmatched_entries));
      }
      break;
    }

    case msg_search_clicked: {
      if (search_text_control_->TextView()->Text().empty()) {
        // Shouldn't really come here
        search_btn_->SetEnabled(false);
        break;
      }

      BMessage msg;
      get_settings(msg, msg_search);
      (void)caller_window_.SendMessage(msg);
      if (!msg.GetBool(persistent_field, false)) {
        (void)PostMessage(kQuitRequested);
      }
      break;
    }

    default:
      BWindow::MessageReceived(message);
      break;
  }
}

int32 SearchWindow::expression_type() const {
  // Return the expression code from the menu field object m_matchField
  const int32 index = match_field_->Menu()->FindMarkedIndex();
  if (index < kStartsWith || index > kRegexpMatch) {
    return kNone;
  }

  return index;
}

int32 SearchWindow::field() const {
  // The field of the column that is selected in the m_columnField menu
  const int32 index = column_field_->Menu()->FindMarkedIndex();
  return index >= 0 && std::cmp_less(index, fields_.size())
             ? fields_[static_cast<size_t>(index)]
             : 0;
}

void SearchWindow::set_tool_tips() {
  all_entries_opt_->SetToolTip(str(s_search_all_entries_bh));
  visible_entries_opt_->SetToolTip(str(s_search_visible_entries_bh));
  sel_entries_opt_->SetToolTip(str(s_search_selected_entries_bh));
  add_to_sel_chk_->SetToolTip(str(s_search_add_to_selection_bh));
  ignore_case_chk_->SetToolTip(str(s_search_ignore_case_bh));
  invert_chk_->SetToolTip(str(s_search_invert_bh));
  search_text_control_->SetToolTip(str(s_search_for_bh));
  match_field_->SetToolTip(str(s_search_match_bh));
  column_field_->SetToolTip(str(s_search_column_bh));
  persistent_chk_->SetToolTip(str(s_search_persistent_bh));
}

void SearchWindow::get_settings(BMessage& msg, uint32 msgwhat) const {
  msg.what = msgwhat;
  (void)msg.AddInt32(expr_type_field, expression_type());
  (void)msg.AddString(expr_field, search_text_control_->TextView()->Text());
  (void)msg.AddInt32(search_field_field, field());
  (void)msg.AddBool(ignore_case_field, ignore_case_chk_->Value() == kControlOn);
  (void)msg.AddBool(invert_selection_field, invert_chk_->Value() == kControlOn);
  (void)msg.AddBool(add_to_selection_field,
                    add_to_sel_chk_->Value() == kControlOn);
  (void)msg.AddBool(search_selection_field,
                    sel_entries_opt_->Value() == kControlOn);
  (void)msg.AddBool(all_files_field, all_entries_opt_->Value() == kControlOn);
  (void)msg.AddBool(persistent_field, persistent_chk_->Value() == kControlOn);
  (void)msg.AddRect(window_rect_field, Frame());
}

}  // namespace beezer_app
