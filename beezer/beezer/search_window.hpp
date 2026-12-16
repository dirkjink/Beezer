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
#include <libngui/messenger.hpp>
#include <libngui/window.hpp>

#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

constexpr std::uint32_t msg_all_entries = '_all';
constexpr std::uint32_t msg_visible_entries = '_vsb';
constexpr std::uint32_t msg_selected_entries = '_sel';
constexpr std::uint32_t msg_search_clicked = '_scl';
constexpr std::uint32_t msg_search_text_modified = 'stmf';
constexpr std::uint32_t msg_search_closed = 'Xsrc';

// NewGUI port: the caller shows it and hands it to Looper::run(). The columns
// to search come as their field numbers and titles (Haiku's version had the
// column pointers and the archiver); msg_search and, when it closes,
// msg_search_closed with the settings go to the caller's messenger.
class SearchWindow : public Window {
 public:
  SearchWindow(
      Messenger caller, const Message* load_message, const char* archive_name,
      const std::vector<std::pair<std::int32_t, std::string>>& columns);
  ~SearchWindow() override;
  SearchWindow(const SearchWindow&) = delete;
  SearchWindow& operator=(const SearchWindow&) = delete;
  SearchWindow(SearchWindow&&) = delete;
  SearchWindow& operator=(SearchWindow&&) = delete;

  // Inherited hooks
  void message_received(Message* message) override;

  // Additional hooks
  std::int32_t expression_type() const;
  std::int32_t field() const;
  void set_tool_tips();
  void get_settings(Message& msg, std::uint32_t msgwhat) const;

 private:
  // Private members
  std::vector<std::int32_t> fields_;
  Messenger caller_window_;
  widgets::TextField* search_text_control_;
  widgets::Button* search_btn_;
  widgets::MenuField *column_field_, *match_field_;
  widgets::RadioButton *all_entries_opt_, *visible_entries_opt_,
      *sel_entries_opt_;
  widgets::CheckBox *add_to_sel_chk_, *ignore_case_chk_, *invert_chk_,
      *persistent_chk_;
};

}  // namespace beezer_app
