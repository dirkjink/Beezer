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
#include <beezer/prefs_view.hpp>

#include <libngui/FilePanel.hpp>

#include <memory>

namespace beezer_app {

class ImageButton;

// NewGUI port: the folders are chosen in the system's folder dialog; the
// favorite paths are a list of plain items.
class PrefsViewPaths : public PrefsView {
 public:
  PrefsViewPaths(gfx::Rect frame);

  // Inherited hooks
  void MessageReceived(BMessage* message) override;
  void AttachedToWindow() override;
  void render() override;
  void save() override;
  void load() override;

  // Additional hooks
  virtual void toggle_extract_path_view(bool enable);

 private:
  // The handlers of MessageReceived()'s messages
  void on_select_open_path(BMessage* message);
  void on_path_selected(BMessage* message);
  void on_remove_clicked();

  // Private members
  std::unique_ptr<BFilePanel> open_panel_;
  BTextControl *open_path_view_{}, *add_path_view_{}, *extract_path_view_{};
  BButton *open_path_btn_{}, *add_path_btn_{}, *extract_path_btn_{};
  BRadioButton *ark_dir_opt_{}, *use_dir_opt_{};
  BCheckBox* gen_chk_{};
  BListView* fav_list_view_{};
  ImageButton *add_btn_{}, *remove_btn_{};
};

}  // namespace beezer_app
