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

#include <beezer/ark_info_window.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/local_utils.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/static_bitmap_view.hpp>
#include <beezer/ui_constants.hpp>

#include <Entry.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/archiver.hpp>
#include <libbeezer/hash_table.hpp>
#include <libbeezer/list_entry.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/grid_layout.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/status_bar.hpp>
#include <libngui/window.hpp>

#include <array>
#include <cstdio>
#include <ctime>
#include <format>
#include <memory>
#include <optional>
#include <utility>

#include <fcntl.h>

namespace beezer_app {

namespace {

// A label of the left column (right aligned) and its value
std::unique_ptr<widgets::Label> label(const char* name, const char* text,
                                      bool right_aligned) {
  auto view = std::make_unique<widgets::Label>(name, text);
  if (right_aligned) {
    view->set_alignment(layout::HorizontalAlignment::right);
  }
  view->set_explicit_max_size({layout::size_unlimited, layout::size_unset});
  return view;
}

}  // namespace

ArkInfoWindow::ArkInfoWindow(const Messenger& caller_window, Archiver* archiver,
                             const BEntry* entry)
    : Window(gfx::Rect{30, 30, 441, 281}, str(s_ark_info_window_title),
             WindowLook::floating,
             caller_window.is_valid() ? WindowFeel::modal_subset
                                      : WindowFeel::normal,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      entry_(*entry) {
  if (caller_window.is_valid()) {
    (void)add_to_subset(caller_window);
  }

  const SharedBitmap info_bmp =
      BitmapPool::load_app_vector("Img:ArchiveInfo", 32, 32);
  auto info_bmp_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{0, 0, 32, 32}, "ArkInfoWindow:iconView", info_bmp);

  // Add the file name string view (align it vertically with the icon view)
  auto file_name_str =
      std::make_unique<widgets::Label>("ArkInfoWindow:FileNameView", "");
  file_name_str_ = file_name_str.get();
  file_name_str_->set_font(text::Font::bold());

  auto compress_ratio_bar = std::make_unique<widgets::StatusBar>(
      "ArkInfoWindow:CompressRatioBar", str(s_compression_ratio), "");
  compress_ratio_bar_ = compress_ratio_bar.get();
  compress_ratio_bar_->set_bar_height(progressbar_height);
  compress_ratio_bar_->set_bar_color(progress_color);
  compress_ratio_bar_->set_max_value(100);

  auto compressed_size =
      label("ArkInfoWindow:CompressedSizeStr", "0 MiB (0 bytes)", false);
  compressed_size_str_ = compressed_size.get();
  auto original_size =
      label("ArkInfoWindow:OriginalSizeStr", "0 MiB (0 bytes)", false);
  original_size_str_ = original_size.get();
  auto file_count = label("ArkInfoWindow:FileCountStr", "0", false);
  file_count_str_ = file_count.get();
  auto folder_count = label("ArkInfoWindow:FolderCountStr", "0", false);
  folder_count_str_ = folder_count.get();
  auto total_count = label("ArkInfoWindow:TotalCountStr", "0", false);
  total_count_str_ = total_count.get();

  // Other file infos like path, type, created, modified etc.
  auto type = label("ArkInfoWindow:TypeStr", "-", false);
  type_str_ = type.get();
  auto path = label("ArkInfoWindow:PathStr", "/", false);
  path_str_ = path.get();
  auto created = label("ArkInfoWindow:CreatedStr", "-", false);
  created_str_ = created.get();
  auto modified = label("ArkInfoWindow:ModifiedStr", "-", false);
  modified_str_ = modified.get();

  layout::GridLayout* info_layout = nullptr;
  layout::GridLayout* detail_layout = nullptr;
  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(info_bmp_view), 0.0F)
      .add(std::move(file_name_str), 1.0F)
      .add_glue()
      .set_insets(ui_margin, ui_margin, ui_margin, ui_margin)
      .end()
      .add(std::move(compress_ratio_bar))
      .add_grid(layout::use_default_spacing, 5)
      .get_layout(&info_layout)
      .add(label("ArkInfoWindow:_CompressedSizeStr", str(s_compressed_size),
                 true),
           0, 0)
      .add(std::move(compressed_size), 1, 0)
      .add(label("ArkInfoWindow:_OriginalSizeStr", str(s_original_size), true),
           0, 1)
      .add(std::move(original_size), 1, 1)
      .add(label("ArkInfoWindow:_FileCountStr", str(s_number_of_files), true),
           0, 2)
      .add(std::move(file_count), 1, 2)
      .add(label("ArkInfoWindow:_FolderCountStr", str(s_number_of_folders),
                 true),
           0, 3)
      .add(std::move(folder_count), 1, 3)
      .add(label("ArkInfoWindow:_TotalCountStr", str(s_total_entries), true), 0,
           4)
      .add(std::move(total_count), 1, 4)
      .end()
      .add_strut(10)
      .add_grid(layout::use_default_spacing, 5)
      .get_layout(&detail_layout)
      .add(label("ArkInfoWindow:_TypeStr", str(s_type), true), 0, 0)
      .add(std::move(type), 1, 0)
      .add(label("ArkInfoWindow:_PathStr", str(s_path), true), 0, 1)
      .add(std::move(path), 1, 1)
      .add(label("ArkInfoWindow:_CreatedStr", str(s_created), true), 0, 2)
      .add(std::move(created), 1, 2)
      .add(label("ArkInfoWindow:_ModifiedStr", str(s_modified), true), 0, 3)
      .add(std::move(modified), 1, 3)
      .end()
      .set_insets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  info_layout->set_column_weight(0, 0);
  detail_layout->set_column_weight(0, 0);
  detail_layout->align_layout_with(info_layout,
                                   layout::Orientation::horizontal);

  // Now that we have done w/ placing the cntrls, we will getinfo about the
  // archive & write it to the cntrls
  fill_details(archiver);

  // Center window on-screen
  center_on_screen();

  // Restore position from prefs (not size)
  if (prefs_windows().find_bool_def(pf_ark_info_wnd, true)) {
    if (auto point = prefs_windows().find_point(pf_ark_info_wnd_frame)) {
      move_to(*point);
    }
  }
}

bool ArkInfoWindow::quit_requested() {
  if (prefs_windows().find_bool_def(pf_ark_info_wnd, true)) {
    (void)prefs_windows().set_point(pf_ark_info_wnd_frame,
                                    {frame().x0, frame().y0});
  }

  return Window::quit_requested();
}

bool ArkInfoWindow::is_valid() const { return valid_; }

void ArkInfoWindow::fill_details(Archiver* archiver) {
  // NewGUI port: the caller tells when the archive is missing (Haiku's version
  // hid itself and showed the alert)
  if (!entry_.Exists()) {
    return;
  }
  valid_ = true;

  BList* file_list = nullptr;
  BList* dir_list = nullptr;
  archiver->get_lists(file_list, dir_list);

  std::array<char, B_FILE_NAME_LENGTH> name_buf{};
  entry_.GetName(name_buf.data());
  file_name_str_->set_text(name_buf.data());

  BString buf;
  buf = "";
  buf << dir_list->CountItems();
  folder_count_str_->set_text(buf.String());

  buf = "";
  buf << file_list->CountItems();
  file_count_str_->set_text(buf.String());

  buf = "";
  buf << file_list->CountItems() + dir_list->CountItems();
  total_count_str_->set_text(buf.String());

  buf = "";
  buf << archiver->archive_type() << " " << str(s_archive);
  type_str_->set_text(buf.String());

  BEntry parent;
  BPath parent_path;
  entry_.GetParent(&parent);
  parent.GetPath(&parent_path);
  path_str_->set_text(parent_path.Path());

  // NewGUI port: Linux file systems may not know when a file was created; then
  // it is its last status change, which is what Haiku's storage kit gives there
  time_t mod_time = 0;
  time_t cr_time = 0;
  tm mod_tm{};
  tm cr_tm{};
  entry_.GetModificationTime(&mod_time);
  entry_.GetCreationTime(&cr_time);
  localtime_r(&mod_time, &mod_tm);
  localtime_r(&cr_time, &cr_tm);
  std::array<char, 256> date_time_buf{};
  strftime(date_time_buf.data(), 256, "%A, %B %d %Y, %I:%M:%S %p", &mod_tm);
  modified_str_->set_text(date_time_buf.data());
  strftime(date_time_buf.data(), 256, "%A, %B %d %Y, %I:%M:%S %p", &cr_tm);
  created_str_->set_text(date_time_buf.data());

  off_t compressed_size = 0;
  entry_.GetSize(&compressed_size);
  buf = locale_string_from_bytes(compressed_size);
  if (compressed_size >= 1024LL) {
    buf << " (" << comma_format_string(compressed_size) << " bytes)";
  }
  compressed_size_str_->set_text(buf.String());

  // Compute the inflated size from archive entries
  const int32 count = file_list->CountItems();
  off_t original_size = 0L;
  for (int32 i = 0; i < count; i++) {
    ListEntry* item =
        static_cast<HashEntry*>(file_list->ItemAtFast(i))->clv_item;
    if (item != nullptr) {
      original_size += item->m_length;
    }
  }

  buf = locale_string_from_bytes(original_size);
  if (original_size >= 1024LL) {
    buf << " (" << comma_format_string(original_size) << " bytes)";
  }
  original_size_str_->set_text(buf.String());

  // Compute compression ratio (NewGUI port: none for an empty archive, Haiku's
  // divided by 0)
  const float ratio =
      original_size > 0
          ? static_cast<float>(
                100 * static_cast<double>(original_size - compressed_size) /
                static_cast<double>(original_size))
          : -1;
  if (ratio < 0) {  // For pure .tar files we cannot compute ratio at all, if so
                    // don't report -ve
    buf = "n/a";
  } else {
    buf = std::format("{:.1f}%", ratio).c_str();
  }
  compress_ratio_bar_->update(ratio > 0 ? ratio : 0, std::nullopt,
                              std::string_view(buf.String()));
}

}  // namespace beezer_app
