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
#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/window.hpp>

#include <cmath>
#include <memory>
#include <utility>

namespace beezer_app {

InfoBar::InfoBar(gfx::Rect frame, const char* name,
                 const gfx::Color& back_color)
    : View(frame, name,
           ResizingMode{.horizontal = HorizontalFollow::left_right,
                        .vertical = VerticalFollow::top},
           ViewFlag::will_draw),

      horiz_gap_((int32)mk_horiz_spacing),
      vert_gap_((int32)mk_vert_spacing),

      un_hidden_height_(frame.height() - mk_vert_spacing),

      back_color_(back_color),
      light_edge_(white_color) {
  set_view_color(back_color_);
  dark_edge1_ =
      offset_color(look::tint_color(back_color_, look::darken1_tint), -10);
  dark_edge2_ = look::tint_color(back_color_, look::darken2_tint);
  dark_edge3_ = look::tint_color(back_color_, look::darken3_tint);
}

void InfoBar::attached_to_window() {
  View::attached_to_window();
  if (barber_pole_ != nullptr) {
    return;
  }

  // NewGUI port: Haiku's frames are inclusive (right = left + width - 1),
  // NewGUI's not
  const gfx::Rect view_bounds = bounds();
  auto barber_pole = std::make_unique<BarberPole>(
      gfx::Rect{(float)horiz_gap_ + 6, (float)vert_gap_, 1,
                view_bounds.height() - static_cast<float>(vert_gap_) + 1},
      "InfoBar:BarberPole");
  barber_pole_ = barber_pole.get();
  add_child(std::move(barber_pole));

  text::FontHeight fnt_ht{};
  get_font_height(&fnt_ht);
  const float norm_font_height =
      fnt_ht.ascent + fnt_ht.descent + fnt_ht.leading + 2.0F;

  // Use realistic maximums for now, later figure a way to resize this
  // dynamically
  const float one_x = string_width(str(s_infobar_files)) +
                      string_width(str(s_of)) +
                      (2 * string_width(" 9999999"));  // 99 million files
  const float two_x = string_width(str(s_infobar_bytes)) +
                      string_width(str(s_of)) + string_width("(100%)") +
                      (2 * string_width(" 1099511627776"));  // 1 TB

  const float top =
      std::floor((view_bounds.height() / 2) - (norm_font_height / 2) - 1);
  const float bottom = std::ceil((view_bounds.height() / 2) -
                                 (norm_font_height / 2) + norm_font_height) +
                       1;
  const float files_left =
      barber_pole_->frame().x1 + static_cast<float>(horiz_gap_) + 6;
  auto files_str = std::make_unique<BeezerStringView>(
      gfx::Rect{files_left, top, files_left + std::ceil(one_x), bottom},
      "InfoBar:FilesStr", str(s_infobar_files));
  files_str_ = files_str.get();
  add_child(std::move(files_str));
  files_str_->send_mouse_events_to(this);
  update_files_display(0L, 0L, true);
  add_separator_item(files_str_->frame().x1, false);

  const float bytes_left =
      files_str_->frame().x1 + static_cast<float>(horiz_gap_) + 6;
  auto bytes_str = std::make_unique<BeezerStringView>(
      gfx::Rect{bytes_left, top, bytes_left + std::ceil(two_x), bottom},
      "InfoBar:BytesStr", str(s_infobar_bytes));
  bytes_str_ = bytes_str.get();
  add_child(std::move(bytes_str));
  bytes_str_->send_mouse_events_to(this);
  update_bytes_display(0L, 0L, true);
  add_separator_item(files_str_->frame().x1 + static_cast<float>(horiz_gap_) +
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

void InfoBar::draw(look::DrawContext& context) { render_edges(context.canvas); }

void InfoBar::render_edges(gfx::Canvas& canvas) {
  const gfx::Rect view_bounds = bounds();
  const float right = view_bounds.x1 - 1;
  const float bottom = view_bounds.y1 - 1;
  const gfx::Color mid_col = offset_color(dark_edge1_, 20);
  const gfx::Color mid_col_dark = dark_edge2_;

  float right_limit = 0.0F;
  if (!is_hidden_ &&
      !prefs_interface().find_bool_def(pf_full_length_bars, false)) {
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

void InfoBar::mouse_down(gfx::Point point) {
  // Right click detection
  const Message* message = window()->current_message();
  if (message != nullptr && message->get_int32("buttons", 0) == 2) {
    toggle();
  }

  View::mouse_down(point);
}

void InfoBar::toggle() {
  const int32 separator_count = separator_list_.CountItems();
  if (!is_hidden_) {
    barber_pole_->hide();
    for (int32 i = 0L; i < separator_count; i++) {
      static_cast<View*>(separator_list_.ItemAtFast(i))->hide();
    }

    resize_by(0, -un_hidden_height_);
  } else {
    if (barber_pole_->is_animating()) {
      barber_pole_->show();
    }

    for (int32 i = 0L; i < separator_count; i++) {
      static_cast<View*>(separator_list_.ItemAtFast(i))->show();
    }

    resize_by(0, un_hidden_height_);
  }

  is_hidden_ = !is_hidden_;
  invalidate();

  // Inform the window about our state change
  Message notifier_message(msg_infobar_toggled);
  (void)notifier_message.add_bool(hidden_field, is_hidden_);
  (void)notifier_message.add_float(bar_height_field, un_hidden_height_);
  (void)window()->post_message(notifier_message);
}

View* InfoBar::add_separator_view(float x, float top, float bottom_inset,
                                  const gfx::Color& color, const char* name) {
  auto view = std::make_unique<View>(
      gfx::Rect{x, top, x + 1, bounds().y1 - bottom_inset}, name,
      follow_left_top, ViewFlag::will_draw);
  view->set_view_color(color);
  View* added = view.get();
  add_child(std::move(view));
  return added;
}

void InfoBar::add_separator_item(float x, bool final_separator) {
  const gfx::Color mid_col = offset_color(dark_edge1_, 20);
  View* sep_view_edge1 =
      add_separator_view(x, 1, 2, mid_col, "Infobar:Separator");
  x++;
  View* sep_view =
      add_separator_view(x, 0, 1, dark_edge2_, "InfoBar:Separator");
  x++;

  if (!final_separator) {
    View* sep_view_edge2 =
        add_separator_view(x, 0, 1, light_edge_, "InfoBar:SeparatorEdge");
    x++;
    separator_list_.AddItem(sep_view_edge2);
  }

  if (final_separator) {
    final_sep_edge_ = sep_view_edge1;
    final_sep_ = sep_view;

    // If full length bars are needed by user then hide the final separators
    if (prefs_interface().find_bool_def(pf_full_length_bars, false)) {
      final_sep_edge_->hide();
      final_sep_->hide();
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
    return frame().height() - static_cast<float>(vert_gap_);
  }
  return frame().height();
}

void InfoBar::redraw() {
  // Called when preferences have changed
  if (final_sep_edge_ == nullptr || final_sep_ == nullptr) {
    return;
  }

  // If full length bars are needed by user then hide the final separators
  if (prefs_interface().find_bool_def(pf_full_length_bars, false)) {
    final_sep_edge_->hide();
    final_sep_->hide();
  } else {
    final_sep_edge_->show();
    final_sep_->show();
  }

  invalidate();
}

}  // namespace beezer_app
