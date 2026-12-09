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
#include <libngui/Bitmap.hpp>
#include <libngui/IconUtils.hpp>
#include <libngui/MimeType.hpp>

#include <cmath>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>

#include <unistd.h>

namespace beezer_app {

BitmapPool* glob_bitmap_pool;
int32 BitmapPool::m_run_count = 0;

namespace {

// Haiku's version named its icons by their resources (Beezer.rdef); these are
// the SVGs converted from the Icon-O-Matic files in Icons/ that the resources
// were exported from
struct IconName {
  std::string_view resource;
  std::string_view file;
};

constexpr IconName icon_files[] = {
    {"BEOS:ICON", "Startup_New"},
    {"Img:New", "File_Archive_Template"},
    {"Img:OpenRecent", "Startup_Open_Recent2"},
    {"Img:Prefs", "Prefs_Interface4"},
    {"Img:Tools", "Toolbox"},
    {"Img:Search", "Toolbar_Search"},
    {"Img:SearchDisabled", "Toolbar_Search_Disabled"},
    {"Img:Extract", "Prefs_Extract"},
    {"Img:ExtractDisabled", "Prefs_Extract_Disabled"},
    {"Img:View", "Toolbar_View"},
    {"Img:ViewDisabled", "Toolbar_View_Disabled"},
    {"Img:Add", "Toolbar_Add"},
    {"Img:AddDisabled", "Toolbar_Add_Disabled"},
    {"Img:Delete", "Toolbar_Delete"},
    {"Img:DeleteDisabled", "Toolbar_Delete_Disabled"},
    {"Img:DeleteStatus", "Archive_Delete"},
    {"Img:TestStatus", "Archive_Test"},
    {"Img:ArchiveInfo", "Archive_Info"},
    {"Img:Comment", "Archive_Comment"},
    {"Img:SearchArchive", "Archive_Search"},
    {"Img:ExtractStatus", "Archive_Extract"},
    {"Img:AddStatus", "Archive_Add"},
    {"Img:FileSplitter", "Split"},
    {"Img:FileJoiner", "Join"},
    {"Img:WarnAlert", "WarnAlert"},
    {"Img:PlusSign", "plus"},
    {"Img:MinusSign", "minus2"},
    {"Img:Prefs_State", "Prefs_State"},
    {"Img:Prefs_Windows", "Prefs_Windows"},
    {"Img:Prefs_Extract", "Prefs_Extract"},
    {"Img:Prefs_Add", "Prefs_Add"},
    {"Img:Prefs_Interface", "Prefs_Interface"},
    {"Img:Prefs_Recent", "Prefs_Recent"},
    {"Img:Prefs_Misc", "Prefs_Misc"},
};

std::mutex icon_directory_lock;
std::filesystem::path cached_icon_directory;

std::filesystem::path executable_directory() {
  char buffer[B_PATH_NAME_LENGTH];
  const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
  if (length <= 0) {
    return std::filesystem::current_path();
  }
  return std::filesystem::path(std::string(buffer, (size_t)length))
      .parent_path();
}

std::shared_ptr<BBitmap> new_icon(int width, int height) {
  return std::make_shared<BBitmap>(gfx::Rect{0, 0, (float)width, (float)height},
                                   BColorSpace::RGBA32);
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

  // The BitmapPool object is a global object referenced through
  // "_glob_bitmap_pool" pointer. _glob_bitmap_pool is created on heap by
  // beezer.cpp and freed by the same. Other classes/files simply access (but
  // don't modify) the bitmaps from _glob_bitmap_pool

  // The reason why we alloc bitmaps here is because IF we make AppUtils
  // (globally) make these allocs the app crashes as BBitmap requires be_app to
  // be running BEFORE use of BBitmap whereas AppUtils is a separate class
  // initialized before be_app, it is also used in Archiver

  if (atomic_add(&m_run_count, 1) != 0) {
    debugger("only one BitmapPool instance allowed/necessary");
  }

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
  atomic_add(&m_run_count, -1);
}

void BitmapPool::set_icon_directory(const std::filesystem::path& directory) {
  std::lock_guard<std::mutex> locker(icon_directory_lock);
  cached_icon_directory = directory;
}

std::filesystem::path BitmapPool::icon_directory() {
  std::lock_guard<std::mutex> locker(icon_directory_lock);
  if (cached_icon_directory.empty()) {
    cached_icon_directory =
        data_directory(executable_directory()) / "icons" / "beezer";
  }
  return cached_icon_directory;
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
  // then the generic file's if the type has none (GetTypeIcon() does both)
  const BMimeType mime(mimestring);
  if (!mime.IsValid()) {
    return nullptr;
  }

  auto icon = new_icon(width, height);
  if (!BIconUtils::GetTypeIcon(mime, icon.get()).has_value()) {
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
  if (!BIconUtils::GetVectorIcon(data, icon.get()).has_value()) {
    return nullptr;
  }
  return icon;
}

}  // namespace beezer_app
