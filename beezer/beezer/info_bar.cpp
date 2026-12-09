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

#include <beezer/info_bar.hpp>

#include <beezer/barber_pole.hpp>
#include <beezer/beezer_string_view.hpp>
#include <beezer/draw_utils.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/ui_constants.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cmath>
#include <memory>
#include <utility>

namespace beezer_app {

InfoBar::InfoBar(gfx::Rect frame, const char* name,
                 const gfx::Color& back_color)
    : BView(frame, name,
            BResizingMode{.horizontal = BHorizontalFollow::LeftRight,
                          .vertical = BVerticalFollow::Top},
            BViewFlag::WillDraw),

      horiz_gap_((int32)mk_horiz_spacing),
      vert_gap_((int32)mk_vert_spacing),

      un_hidden_height_(frame.Height() - mk_vert_spacing),

      back_color_(back_color),
      light_edge_(white_color) {
  SetViewColor(back_color_);
  dark_edge1_ = offset_color(TintColor(back_color_, kDarken1Tint), -10);
  dark_edge2_ = TintColor(back_color_, kDarken2Tint);
  dark_edge3_ = TintColor(back_color_, kDarken3Tint);
}

InfoBar::~InfoBar() = default;

void InfoBar::AttachedToWindow() {
  BView::AttachedToWindow();
  if (barber_pole_ != nullptr) {
    return;
  }

  // NewGUI port: Haiku's frames are inclusive (right = left + width - 1),
  // NewGUI's not
  const gfx::Rect bounds = Bounds();
  auto barber_pole = std::make_unique<BarberPole>(
      gfx::Rect{.x0 = (float)horiz_gap_ + 6,
                .y0 = (float)vert_gap_,
                .x1 = 1,
                .y1 = bounds.Height() - static_cast<float>(vert_gap_) + 1},
      "InfoBar:BarberPole");
  barber_pole_ = barber_pole.get();
  AddChild(std::move(barber_pole));

  FontHeight fnt_ht{};
  GetFontHeight(&fnt_ht);
  const float norm_font_height =
      fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading + 2.0F;

  // Use realistic maximums for now, later figure a way to resize this
  // dynamically
  const float one_x = StringWidth(str(s_infobar_files)) +
                      StringWidth(str(s_of)) +
                      (2 * StringWidth(" 9999999"));  // 99 million files
  const float two_x = StringWidth(str(s_infobar_bytes)) +
                      StringWidth(str(s_of)) + StringWidth("(100%)") +
                      (2 * StringWidth(" 1099511627776"));  // 1 TB

  const float top =
      std::floor((bounds.Height() / 2) - (norm_font_height / 2) - 1);
  const float bottom = std::ceil((bounds.Height() / 2) -
                                 (norm_font_height / 2) + norm_font_height) +
                       1;
  const float files_left =
      barber_pole_->Frame().x1 + static_cast<float>(horiz_gap_) + 6;
  auto files_str = std::make_unique<BeezerStringView>(
      gfx::Rect{.x0 = files_left,
                .y0 = top,
                .x1 = files_left + std::ceil(one_x),
                .y1 = bottom},
      "InfoBar:FilesStr", str(s_infobar_files));
  files_str_ = files_str.get();
  AddChild(std::move(files_str));
  files_str_->send_mouse_events_to(this);
  update_files_display(0L, 0L, true);
  add_separator_item(files_str_->Frame().x1, false);

  const float bytes_left =
      files_str_->Frame().x1 + static_cast<float>(horiz_gap_) + 6;
  auto bytes_str = std::make_unique<BeezerStringView>(
      gfx::Rect{.x0 = bytes_left,
                .y0 = top,
                .x1 = bytes_left + std::ceil(two_x),
                .y1 = bottom},
      "InfoBar:BytesStr", str(s_infobar_bytes));
  bytes_str_ = bytes_str.get();
  AddChild(std::move(bytes_str));
  bytes_str_->send_mouse_events_to(this);
  update_bytes_display(0L, 0L, true);
  add_separator_item(files_str_->Frame().x1 + static_cast<float>(horiz_gap_) +
                         6 + std::ceil(two_x),
                     true);
}

void InfoBar::update_files_display(int32 selected_count, int32 total_count,
                                   bool set_total_count) {
  if (set_total_count) {
    files_total_ = total_count;
  }

  selected_files_ = selected_count;
  update_by(0, 0);
}

void InfoBar::update_bytes_display(int64 selected_bytes, int64 total_bytes,
                                   bool set_total_bytes) {
  if (set_total_bytes) {
    total_bytes_ = total_bytes;
  }

  selected_bytes_ = selected_bytes;
  update_by(0, 0);
}

void InfoBar::update_by(int32 count_by, int64 bytes_by) {
  selected_files_ += count_by;
  selected_bytes_ += bytes_by;
  if (files_str_ == nullptr || bytes_str_ == nullptr) {
    return;
  }

  BString files;
  files << str(s_infobar_files) << selected_files_ << " " << str(s_of) << " "
        << files_total_;
  files_str_->set_text(files.String());

  const int percent = total_bytes_ > 0
                          ? (int)(static_cast<double>(selected_bytes_) /
                                  static_cast<double>(total_bytes_) * 100)
                          : 0;
  BString bytes;
  bytes << str(s_infobar_bytes) << selected_bytes_ << " " << str(s_of) << " "
        << total_bytes_ << " (" << (int32)percent << "%)";
  bytes_str_->set_text(bytes.String());
}

void InfoBar::Draw(DrawContext& context) { render_edges(context.canvas); }

void InfoBar::render_edges(gfx::Canvas& canvas) {
  const gfx::Rect bounds(Bounds());
  const float right = bounds.x1 - 1;
  const float bottom = bounds.y1 - 1;
  const gfx::Color mid_col = offset_color(dark_edge1_, 20);
  const gfx::Color mid_col_dark = dark_edge2_;

  float right_limit = 0.0F;
  if (!is_hidden_ &&
      !prefs_interface.find_bool_def(pf_full_length_bars, false)) {
    right_limit = final_x_ - 2;
  } else {
    right_limit = right;
  }

  // Draw the dark borders first
  draw_pixel_line(canvas, 0, bottom, right, bottom, mid_col_dark);
  draw_pixel_line(canvas, 0, bottom - 1, right_limit, bottom - 1, mid_col);

  // Draw the light edges
  draw_pixel_line(canvas, 0, 0, 0, bottom - 1, light_edge_);
  draw_pixel_line(canvas, 0, 0, right_limit, 0, light_edge_);
}

void InfoBar::MouseDown(gfx::Point point) {
  // Right click detection
  const BMessage* message = Window()->CurrentMessage();
  if (message != nullptr && message->GetInt32("buttons", 0) == 2) {
    toggle();
  }

  BView::MouseDown(point);
}

void InfoBar::toggle() {
  const int32 separator_count = separator_list_.CountItems();
  if (!is_hidden_) {
    barber_pole_->Hide();
    for (int32 i = 0L; i < separator_count; i++) {
      static_cast<BView*>(separator_list_.ItemAtFast(i))->Hide();
    }

    ResizeBy(0, -un_hidden_height_);
  } else {
    if (barber_pole_->is_animating()) {
      barber_pole_->Show();
    }

    for (int32 i = 0L; i < separator_count; i++) {
      static_cast<BView*>(separator_list_.ItemAtFast(i))->Show();
    }

    ResizeBy(0, un_hidden_height_);
  }

  is_hidden_ = !is_hidden_;
  Invalidate();

  // Inform the window about our state change
  BMessage notifier_message(msg_infobar_toggled);
  (void)notifier_message.AddBool(hidden_field, is_hidden_);
  (void)notifier_message.AddFloat(bar_height_field, un_hidden_height_);
  (void)Window()->PostMessage(notifier_message);
}

BView* InfoBar::add_separator_view(float x, float top, float bottom_inset,
                                   const gfx::Color& color, const char* name) {
  auto view = std::make_unique<BView>(
      gfx::Rect{
          .x0 = x, .y0 = top, .x1 = x + 1, .y1 = Bounds().y1 - bottom_inset},
      name, kFollowLeftTop, BViewFlag::WillDraw);
  view->SetViewColor(color);
  BView* added = view.get();
  AddChild(std::move(view));
  return added;
}

void InfoBar::add_separator_item(float x, bool final_separator) {
  const gfx::Color mid_col = offset_color(dark_edge1_, 20);
  BView* sep_view_edge1 =
      add_separator_view(x, 1, 2, mid_col, "Infobar:Separator");
  x++;
  BView* sep_view =
      add_separator_view(x, 0, 1, dark_edge2_, "InfoBar:Separator");
  x++;

  if (!final_separator) {
    BView* sep_view_edge2 =
        add_separator_view(x, 0, 1, light_edge_, "InfoBar:SeparatorEdge");
    x++;
    separator_list_.AddItem(sep_view_edge2);
  }

  if (final_separator) {
    final_sep_edge_ = sep_view_edge1;
    final_sep_ = sep_view;

    // If full length bars are needed by user then hide the final separators
    if (prefs_interface.find_bool_def(pf_full_length_bars, false)) {
      final_sep_edge_->Hide();
      final_sep_->Hide();
    }
  }

  separator_list_.AddItem(sep_view);
  separator_list_.AddItem(sep_view_edge1);

  x++;
  if (final_separator) {
    final_x_ = x;
  }
}

bool InfoBar::is_shown() const { return !is_hidden_; }

BarberPole* InfoBar::load_indicator() const { return barber_pole_; }

float InfoBar::height() const {
  if (is_hidden_) {
    return Frame().Height() - static_cast<float>(vert_gap_);
  }
  return Frame().Height();
}

void InfoBar::redraw() {
  // Called when preferences have changed
  if (final_sep_edge_ == nullptr || final_sep_ == nullptr) {
    return;
  }

  // If full length bars are needed by user then hide the final separators
  if (prefs_interface.find_bool_def(pf_full_length_bars, false)) {
    final_sep_edge_->Hide();
    final_sep_->Hide();
  } else {
    final_sep_edge_->Show();
    final_sep_->Show();
  }

  Invalidate();
}

}  // namespace beezer_app
