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

#pragma once

#include <beezer/namespaces.hpp>

#include <libbeezer/newgui.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Window.hpp>

#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

#define M_ALL_ENTRIES '_all'
#define M_VISIBLE_ENTRIES '_vsb'
#define M_SELECTED_ENTRIES '_sel'
#define M_SEARCH_CLICKED '_scl'
#define M_SEARCH_TEXT_MODIFIED 'stmf'
#define M_SEARCH_CLOSED 'Xsrc'

// NewGUI port: the caller shows it and hands it to BLooper::Run(). The columns
// to search come as their field numbers and titles (Haiku's version had the
// column pointers and the archiver); M_SEARCH and, when it closes,
// M_SEARCH_CLOSED with the settings go to the caller's messenger.
class SearchWindow : public BWindow {
 public:
  SearchWindow(const BMessenger& caller, const BMessage* load_message,
               const char* archive_name,
               const std::vector<std::pair<int32, std::string>>& columns);
  ~SearchWindow() override;

  // Inherited hooks
  void MessageReceived(BMessage* message) override;

  // Additional hooks
  int32 expression_type() const;
  int32 field() const;
  void set_tool_tips();
  void get_settings(BMessage& msg, uint32 msgwhat) const;

 private:
  // Private members
  std::vector<int32> fields_;
  BMessenger caller_window_;
  BTextControl* search_text_control_;
  BButton* search_btn_;
  BMenuField *column_field_, *match_field_;
  BRadioButton *all_entries_opt_, *visible_entries_opt_, *sel_entries_opt_;
  BCheckBox *add_to_sel_chk_, *ignore_case_chk_, *invert_chk_, *persistent_chk_;
};

}  // namespace beezer_app
