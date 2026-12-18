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

#include <beezer/bitmap_pool.hpp>

#include <OS.h>
#include <StorageDefs.h>
#include <SupportDefs.h>
#include <libngui/gfx/bitmap.hpp>
#include <libngui/gfx/icon_utils.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/mime_type.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <unistd.h>

namespace beezer_app {

namespace {

// Haiku's version named its icons by their resources (Beezer.rdef); these are
// the SVGs converted from the Icon-O-Matic files in Icons/ that the resources
// were exported from
struct IconName {
  std::string_view resource;
  std::string_view file;
};

constexpr auto icon_files = std::to_array<IconName>({
    {.resource = "BEOS:ICON", .file = "Startup_New"},
    {.resource = "Img:New", .file = "File_Archive_Template"},
    {.resource = "Img:OpenRecent", .file = "Startup_Open_Recent2"},
    {.resource = "Img:Prefs", .file = "Prefs_Interface4"},
    {.resource = "Img:Tools", .file = "Toolbox"},
    {.resource = "Img:Search", .file = "Toolbar_Search"},
    {.resource = "Img:SearchDisabled", .file = "Toolbar_Search_Disabled"},
    {.resource = "Img:Extract", .file = "Prefs_Extract"},
    {.resource = "Img:ExtractDisabled", .file = "Prefs_Extract_Disabled"},
    {.resource = "Img:View", .file = "Toolbar_View"},
    {.resource = "Img:ViewDisabled", .file = "Toolbar_View_Disabled"},
    {.resource = "Img:Add", .file = "Toolbar_Add"},
    {.resource = "Img:AddDisabled", .file = "Toolbar_Add_Disabled"},
    {.resource = "Img:Delete", .file = "Toolbar_Delete"},
    {.resource = "Img:DeleteDisabled", .file = "Toolbar_Delete_Disabled"},
    {.resource = "Img:DeleteStatus", .file = "Archive_Delete"},
    {.resource = "Img:TestStatus", .file = "Archive_Test"},
    {.resource = "Img:ArchiveInfo", .file = "Archive_Info"},
    {.resource = "Img:Comment", .file = "Archive_Comment"},
    {.resource = "Img:SearchArchive", .file = "Archive_Search"},
    {.resource = "Img:ExtractStatus", .file = "Archive_Extract"},
    {.resource = "Img:AddStatus", .file = "Archive_Add"},
    {.resource = "Img:FileSplitter", .file = "Split"},
    {.resource = "Img:FileJoiner", .file = "Join"},
    {.resource = "Img:WarnAlert", .file = "WarnAlert"},
    {.resource = "Img:PlusSign", .file = "plus"},
    {.resource = "Img:MinusSign", .file = "minus2"},
    {.resource = "Img:Prefs_State", .file = "Prefs_State"},
    {.resource = "Img:Prefs_Windows", .file = "Prefs_Windows"},
    {.resource = "Img:Prefs_Extract", .file = "Prefs_Extract"},
    {.resource = "Img:Prefs_Add", .file = "Prefs_Add"},
    {.resource = "Img:Prefs_Interface", .file = "Prefs_Interface"},
    {.resource = "Img:Prefs_Recent", .file = "Prefs_Recent"},
    {.resource = "Img:Prefs_Misc", .file = "Prefs_Misc"},
});

// The directory of Beezer's icons, found on first use, and its lock
struct IconDirectory {
  std::mutex lock;
  std::filesystem::path path;
};

IconDirectory& icon_directory_state() {
  static IconDirectory state;
  return state;
}

// The pool that exists, if one does
BitmapPool*& current_pool() {
  static BitmapPool* pool = nullptr;
  return pool;
}

std::filesystem::path executable_directory() {
  std::array<char, B_PATH_NAME_LENGTH> buffer{};
  const auto length =
      readlink("/proc/self/exe", buffer.data(), sizeof(buffer) - 1);
  if (length <= 0) {
    return std::filesystem::current_path();
  }
  return std::filesystem::path(std::string(buffer.data(), (size_t)length))
      .parent_path();
}

std::shared_ptr<gfx::Bitmap> new_icon(int width, int height) {
  return std::make_shared<gfx::Bitmap>(
      gfx::Rect{0, 0, (float)width, (float)height}, gfx::ColorSpace::rgba32);
}

}  // namespace

BitmapPool::BitmapPool() {
  // The purpose of this BitmapPool is to maintain a global list of bitmap
  // images, inorder to avoid bitmap redundancy i.e. holding multiple copies of
  // bitmaps for, say, each window. Now all bitmaps are allocated on the heap -
  // once - and only one copy is present in memory at any time for an instance
  // of the application. The application is not intended for multiple
  // launches... and thus we won't take effort to create "area"s in memory and
  // try sharing, a waste of time

  // The BitmapPool object is reached through BitmapPool::current(). Beezer
  // creates it and frees it. Other classes/files simply access (but don't
  // modify) the bitmaps from it

  // The reason why we alloc bitmaps here is because IF we make AppUtils
  // (globally) make these allocs the app crashes as BBitmap requires be_app to
  // be running BEFORE use of BBitmap whereas AppUtils is a separate class
  // initialized before be_app, it is also used in Archiver

  if (current_pool() != nullptr) {
    debugger("only one BitmapPool instance allowed/necessary");
  }
  current_pool() = this;

  folder_bmp = load_system_vector("application/x-vnd.Be-directory", 16, 16);
  executable_bmp =
      load_system_vector("application/x-vnd.Be-elfexecutable", 16, 16);
  html_bmp = load_system_vector("text/html", 16, 16);
  text_bmp = load_system_vector("text/plain", 16, 16);
  source_bmp = load_system_vector("text/x-source-code", 16, 16);
  audio_bmp = load_system_vector("audio", 16, 16);
  archive_bmp = load_system_vector("application/zip", 16, 16);
  package_bmp = load_system_vector("application/x-scode-UPkg", 16, 16);
  pdf_bmp = load_system_vector("application/pdf", 16, 16);
  image_bmp = load_system_vector("image", 16, 16);

  // The **ORDER** in which the bmps are added to the list is critical
  icon_list = {folder_bmp, executable_bmp, html_bmp,    text_bmp, source_bmp,
               audio_bmp,  archive_bmp,    package_bmp, pdf_bmp,  image_bmp};

  tbar_new_bmp = load_app_vector("Img:New", 20, 20);
  tbar_open_bmp = load_system_vector("application/x-vnd.Be-directory", 20, 20);
  tbar_open_recent_bmp = load_app_vector("Img:OpenRecent", 20, 20);
  tbar_prefs_bmp = load_app_vector("Img:Prefs", 20, 20);
  tbar_tools_bmp = load_app_vector("Img:Tools", 20, 20);
  tbar_search_disabled_bmp = load_app_vector("Img:SearchDisabled", 20, 20);
  tbar_search_bmp = load_app_vector("Img:Search", 20, 20);
  tbar_extract_disabled_bmp = load_app_vector("Img:ExtractDisabled", 20, 20);
  tbar_extract_bmp = load_app_vector("Img:Extract", 20, 20);
  tbar_view_disabled_bmp = load_app_vector("Img:ViewDisabled", 20, 20);
  tbar_view_bmp = load_app_vector("Img:View", 20, 20);
  tbar_add_disabled_bmp = load_app_vector("Img:AddDisabled", 20, 20);
  tbar_add_bmp = load_app_vector("Img:Add", 20, 20);
  tbar_delete_disabled_bmp = load_app_vector("Img:DeleteDisabled", 20, 20);
  tbar_delete_bmp = load_app_vector("Img:Delete", 20, 20);

  small_app_icon = load_app_vector("BEOS:ICON", 16, 16);

  large_app_icon = load_app_vector("BEOS:ICON", 32, 32);
}

BitmapPool::~BitmapPool() {
  // The bitmaps go with the last one showing them
  current_pool() = nullptr;
}

BitmapPool* BitmapPool::current() { return current_pool(); }

void BitmapPool::set_icon_directory(const std::filesystem::path& directory) {
  IconDirectory& state = icon_directory_state();
  const std::lock_guard<std::mutex> locker(state.lock);
  state.path = directory;
}

std::filesystem::path BitmapPool::icon_directory() {
  IconDirectory& state = icon_directory_state();
  const std::lock_guard<std::mutex> locker(state.lock);
  if (state.path.empty()) {
    state.path = data_directory(executable_directory()) / "icons" / "beezer";
  }
  return state.path;
}

std::filesystem::path BitmapPool::data_directory(
    const std::filesystem::path& executable_directory) {
  std::error_code error;
  if (std::filesystem::is_directory(executable_directory / "icons" / "beezer",
                                    error)) {
    return executable_directory;
  }
  return (executable_directory / BEEZER_DATA_FROM_PROGRAM).lexically_normal();
}

SharedBitmap BitmapPool::load_system_vector(const char* mimestring, int width,
                                            int height) {
  // NewGUI's Haiku icons by type; like Haiku's version, the supertype's and
  // then the generic file's if the type has none (get_type_icon() does both)
  const MimeType mime(mimestring);
  if (!mime.is_valid()) {
    return nullptr;
  }

  auto icon = new_icon(width, height);
  if (!gfx::IconUtils::get_type_icon(mime, *icon).has_value()) {
    return nullptr;
  }
  return icon;
}

SharedBitmap BitmapPool::load_app_vector(const char* resource, int width,
                                         int height) {
  std::string_view file;
  for (const IconName& name : icon_files) {
    if (name.resource == resource) {
      file = name.file;
      break;
    }
  }
  if (file.empty()) {
    return nullptr;
  }

  std::ifstream input(icon_directory() / (std::string(file) + ".svg"),
                      std::ios::binary);
  if (!input) {
    return nullptr;
  }
  const std::vector<uint8> data((std::istreambuf_iterator<char>(input)),
                                std::istreambuf_iterator<char>());

  auto icon = new_icon(width, height);
  if (!gfx::IconUtils::get_vector_icon(std::as_bytes(std::span(data)), *icon)
           .has_value()) {
    return nullptr;
  }
  return icon;
}

}  // namespace beezer_app
