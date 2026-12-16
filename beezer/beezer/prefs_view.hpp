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

#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/namespaces.hpp>

#include <String.h>
#include <libbeezer/newgui.hpp>
#include <libngui/text/font.hpp>

#include <memory>

namespace beezer_app {

constexpr uint32 msg_revert = 'pfrv';

// NewGUI port: a page of the preferences. The pages still place their controls
// with frames below each other, sized with resize_to_preferred(); the revert
// button's message goes up to the window.
class PrefsView : public BevelView {
 public:
  PrefsView(gfx::Rect frame, const char* title, const char* description);

  // Additional hooks
  [[nodiscard]] const char* description() const;
  [[nodiscard]] const char* title() const;
  virtual bool is_checked(widgets::CheckBox* chk_box) const;
  virtual void render();
  virtual void save();
  virtual void load();
  virtual void set_bitmap(SharedBitmap bmp);
  [[nodiscard]] virtual SharedBitmap bitmap() const;

 protected:
  // Protected hooks
  void add_revert_button();

  // Adds a child and returns it
  template <typename ViewType>
  ViewType* add(std::unique_ptr<ViewType> view) {
    ViewType* added = view.get();
    add_child(std::move(view));
    return added;
  }

  // Protected members
  widgets::Button* revert_btn_{nullptr};
  float margin_;
  float v_gap_{1};
  text::Font section_font_;

 private:
  // Private members
  BString title_str_;
  BString description_str_;
  SharedBitmap bitmap_;
};

}  // namespace beezer_app
