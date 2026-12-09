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
#include <libngui/Font.hpp>
#include <libngui/GridLayout.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/StringView.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <array>
#include <cstdio>
#include <ctime>
#include <memory>
#include <optional>
#include <utility>

#include <fcntl.h>

namespace beezer_app {

namespace {

// A label of the left column (right aligned) and its value
std::unique_ptr<BStringView> label(const char* name, const char* text,
                                   bool right_aligned) {
  auto view = std::make_unique<BStringView>(name, text);
  if (right_aligned) {
    view->SetAlignment(BHorizontalAlignment::Right);
  }
  view->SetExplicitMaxSize({.w = kSizeUnlimited, .h = kSizeUnset});
  return view;
}

}  // namespace

ArkInfoWindow::ArkInfoWindow(const BMessenger& caller_window,
                             Archiver* archiver, const BEntry* entry)
    : BWindow(gfx::Rect{.x0 = 30, .y0 = 30, .x1 = 441, .y1 = 281},
              str(s_ark_info_window_title), BWindowLook::Floating,
              caller_window.IsValid() ? BWindowFeel::ModalSubset
                                      : BWindowFeel::Normal,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      entry_(*entry) {
  if (caller_window.IsValid()) {
    (void)AddToSubset(caller_window);
  }

  const SharedBitmap info_bmp =
      BitmapPool::load_app_vector("Img:ArchiveInfo", 32, 32);
  auto info_bmp_view = std::make_unique<StaticBitmapView>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 32, .y1 = 32}, "ArkInfoWindow:iconView",
      info_bmp);

  // Add the file name string view (align it vertically with the icon view)
  auto file_name_str =
      std::make_unique<BStringView>("ArkInfoWindow:FileNameView", "");
  file_name_str_ = file_name_str.get();
  file_name_str_->SetFont(BFont::Bold());

  auto compress_ratio_bar = std::make_unique<BStatusBar>(
      "ArkInfoWindow:CompressRatioBar", str(s_compression_ratio), "");
  compress_ratio_bar_ = compress_ratio_bar.get();
  compress_ratio_bar_->SetBarHeight(progressbar_height);
  compress_ratio_bar_->SetBarColor(progress_color);
  compress_ratio_bar_->SetMaxValue(100);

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

  BGridLayout* info_layout = nullptr;
  BGridLayout* detail_layout = nullptr;
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(info_bmp_view), 0.0F)
      .Add(std::move(file_name_str), 1.0F)
      .AddGlue()
      .SetInsets(ui_margin, ui_margin, ui_margin, ui_margin)
      .End()
      .Add(std::move(compress_ratio_bar))
      .AddGrid(kUseDefaultSpacing, 5)
      .GetLayout(&info_layout)
      .Add(label("ArkInfoWindow:_CompressedSizeStr", str(s_compressed_size),
                 true),
           0, 0)
      .Add(std::move(compressed_size), 1, 0)
      .Add(label("ArkInfoWindow:_OriginalSizeStr", str(s_original_size), true),
           0, 1)
      .Add(std::move(original_size), 1, 1)
      .Add(label("ArkInfoWindow:_FileCountStr", str(s_number_of_files), true),
           0, 2)
      .Add(std::move(file_count), 1, 2)
      .Add(label("ArkInfoWindow:_FolderCountStr", str(s_number_of_folders),
                 true),
           0, 3)
      .Add(std::move(folder_count), 1, 3)
      .Add(label("ArkInfoWindow:_TotalCountStr", str(s_total_entries), true), 0,
           4)
      .Add(std::move(total_count), 1, 4)
      .End()
      .AddStrut(10)
      .AddGrid(kUseDefaultSpacing, 5)
      .GetLayout(&detail_layout)
      .Add(label("ArkInfoWindow:_TypeStr", str(s_type), true), 0, 0)
      .Add(std::move(type), 1, 0)
      .Add(label("ArkInfoWindow:_PathStr", str(s_path), true), 0, 1)
      .Add(std::move(path), 1, 1)
      .Add(label("ArkInfoWindow:_CreatedStr", str(s_created), true), 0, 2)
      .Add(std::move(created), 1, 2)
      .Add(label("ArkInfoWindow:_ModifiedStr", str(s_modified), true), 0, 3)
      .Add(std::move(modified), 1, 3)
      .End()
      .SetInsets(4 * ui_margin, 2 * ui_margin, 4 * ui_margin, 2 * ui_margin);

  info_layout->SetColumnWeight(0, 0);
  detail_layout->SetColumnWeight(0, 0);
  detail_layout->AlignLayoutWith(info_layout, BOrientation::Horizontal);

  // Now that we have done w/ placing the cntrls, we will getinfo about the
  // archive & write it to the cntrls
  fill_details(archiver);

  // Center window on-screen
  CenterOnScreen();

  // Restore position from prefs (not size)
  if (prefs_windows.find_bool_def(pf_ark_info_wnd, true)) {
    if (auto point = prefs_windows.FindPoint(pf_ark_info_wnd_frame)) {
      MoveTo(*point);
    }
  }
}

bool ArkInfoWindow::QuitRequested() {
  if (prefs_windows.find_bool_def(pf_ark_info_wnd, true)) {
    (void)prefs_windows.SetPoint(pf_ark_info_wnd_frame,
                                 {.x = Frame().x0, .y = Frame().y0});
  }

  return BWindow::QuitRequested();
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
  file_name_str_->SetText(name_buf.data());

  BString buf;
  buf = "";
  buf << dir_list->CountItems();
  folder_count_str_->SetText(buf.String());

  buf = "";
  buf << file_list->CountItems();
  file_count_str_->SetText(buf.String());

  buf = "";
  buf << file_list->CountItems() + dir_list->CountItems();
  total_count_str_->SetText(buf.String());

  buf = "";
  buf << archiver->archive_type() << " " << str(s_archive);
  type_str_->SetText(buf.String());

  BEntry parent;
  BPath parent_path;
  entry_.GetParent(&parent);
  parent.GetPath(&parent_path);
  path_str_->SetText(parent_path.Path());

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
  modified_str_->SetText(date_time_buf.data());
  strftime(date_time_buf.data(), 256, "%A, %B %d %Y, %I:%M:%S %p", &cr_tm);
  created_str_->SetText(date_time_buf.data());

  off_t compressed_size = 0;
  entry_.GetSize(&compressed_size);
  buf = locale_string_from_bytes(compressed_size);
  if (compressed_size >= 1024LL) {
    buf << " (" << comma_format_string(compressed_size) << " bytes)";
  }
  compressed_size_str_->SetText(buf.String());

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
  original_size_str_->SetText(buf.String());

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
    std::array<char, 16> ratio_buf{};
    snprintf(ratio_buf.data(), sizeof(ratio_buf), "%.1f", ratio);
    buf = "";
    buf << ratio_buf.data() << "%";
  }
  compress_ratio_bar_->Update(ratio > 0 ? ratio : 0, std::nullopt,
                              std::string_view(buf.String()));
}

}  // namespace beezer_app
