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

BitmapPool* _glob_bitmap_pool;
int32 BitmapPool::m_runCount = 0;

namespace {

// Haiku's version named its icons by their resources (Beezer.rdef); these are
// the SVGs converted from the Icon-O-Matic files in Icons/ that the resources
// were exported from
struct IconName {
  std::string_view resource;
  std::string_view file;
};

constexpr IconName kIconFiles[] = {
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

std::mutex sIconDirectoryLock;
std::filesystem::path sIconDirectory;

std::filesystem::path ExecutableDirectory() {
  char buffer[B_PATH_NAME_LENGTH];
  const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
  if (length <= 0) {
    return std::filesystem::current_path();
  }
  return std::filesystem::path(std::string(buffer, (size_t)length))
      .parent_path();
}

std::shared_ptr<BBitmap> NewIcon(int width, int height) {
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

  if (atomic_add(&m_runCount, 1) != 0) {
    debugger("only one BitmapPool instance allowed/necessary");
  }

  m_folderBmp = LoadSystemVector("application/x-vnd.Be-directory", 16, 16);
  m_executableBmp =
      LoadSystemVector("application/x-vnd.Be-elfexecutable", 16, 16);
  m_htmlBmp = LoadSystemVector("text/html", 16, 16);
  m_textBmp = LoadSystemVector("text/plain", 16, 16);
  m_sourceBmp = LoadSystemVector("text/x-source-code", 16, 16);
  m_audioBmp = LoadSystemVector("audio", 16, 16);
  m_archiveBmp = LoadSystemVector("application/zip", 16, 16);
  m_packageBmp = LoadSystemVector("application/x-scode-UPkg", 16, 16);
  m_pdfBmp = LoadSystemVector("application/pdf", 16, 16);
  m_imageBmp = LoadSystemVector("image", 16, 16);

  // The **ORDER** in which the bmps are added to the list is critical
  m_iconList = {m_folderBmp, m_executableBmp, m_htmlBmp,    m_textBmp,
                m_sourceBmp, m_audioBmp,      m_archiveBmp, m_packageBmp,
                m_pdfBmp,    m_imageBmp};

  m_tbarNewBmp = LoadAppVector("Img:New", 20, 20);
  m_tbarOpenBmp = LoadSystemVector("application/x-vnd.Be-directory", 20, 20);
  m_tbarOpenRecentBmp = LoadAppVector("Img:OpenRecent", 20, 20);
  m_tbarPrefsBmp = LoadAppVector("Img:Prefs", 20, 20);
  m_tbarToolsBmp = LoadAppVector("Img:Tools", 20, 20);
  m_tbarSearchDisabledBmp = LoadAppVector("Img:SearchDisabled", 20, 20);
  m_tbarSearchBmp = LoadAppVector("Img:Search", 20, 20);
  m_tbarExtractDisabledBmp = LoadAppVector("Img:ExtractDisabled", 20, 20);
  m_tbarExtractBmp = LoadAppVector("Img:Extract", 20, 20);
  m_tbarViewDisabledBmp = LoadAppVector("Img:ViewDisabled", 20, 20);
  m_tbarViewBmp = LoadAppVector("Img:View", 20, 20);
  m_tbarAddDisabledBmp = LoadAppVector("Img:AddDisabled", 20, 20);
  m_tbarAddBmp = LoadAppVector("Img:Add", 20, 20);
  m_tbarDeleteDisabledBmp = LoadAppVector("Img:DeleteDisabled", 20, 20);
  m_tbarDeleteBmp = LoadAppVector("Img:Delete", 20, 20);

  m_smallAppIcon = LoadAppVector("BEOS:ICON", 16, 16);

  m_largeAppIcon = LoadAppVector("BEOS:ICON", 32, 32);
}

BitmapPool::~BitmapPool() {
  // The bitmaps go with the last one showing them
  atomic_add(&m_runCount, -1);
}

void BitmapPool::SetIconDirectory(const std::filesystem::path& directory) {
  std::lock_guard<std::mutex> locker(sIconDirectoryLock);
  sIconDirectory = directory;
}

std::filesystem::path BitmapPool::IconDirectory() {
  std::lock_guard<std::mutex> locker(sIconDirectoryLock);
  if (sIconDirectory.empty()) {
    sIconDirectory = DataDirectory(ExecutableDirectory()) / "icons" / "beezer";
  }
  return sIconDirectory;
}

std::filesystem::path BitmapPool::DataDirectory(
    const std::filesystem::path& executableDirectory) {
  std::error_code error;
  if (std::filesystem::is_directory(executableDirectory / "icons" / "beezer",
                                    error)) {
    return executableDirectory;
  }
  return (executableDirectory / BEEZER_DATA_FROM_PROGRAM).lexically_normal();
}

SharedBitmap BitmapPool::LoadSystemVector(const char* mimestring, int width,
                                          int height) {
  // NewGUI's Haiku icons by type; like Haiku's version, the supertype's and
  // then the generic file's if the type has none (GetTypeIcon() does both)
  const BMimeType mime(mimestring);
  if (!mime.IsValid()) {
    return nullptr;
  }

  auto icon = NewIcon(width, height);
  if (!BIconUtils::GetTypeIcon(mime, icon.get()).has_value()) {
    return nullptr;
  }
  return icon;
}

SharedBitmap BitmapPool::LoadAppVector(const char* resource, int width,
                                       int height) {
  std::string_view file;
  for (const IconName& name : kIconFiles) {
    if (name.resource == resource) {
      file = name.file;
      break;
    }
  }
  if (file.empty()) {
    return nullptr;
  }

  std::ifstream input(IconDirectory() / (std::string(file) + ".svg"),
                      std::ios::binary);
  if (!input) {
    return nullptr;
  }
  const std::vector<uint8> data((std::istreambuf_iterator<char>(input)),
                                std::istreambuf_iterator<char>());

  auto icon = NewIcon(width, height);
  if (!BIconUtils::GetVectorIcon(data, icon.get()).has_value()) {
    return nullptr;
  }
  return icon;
}
