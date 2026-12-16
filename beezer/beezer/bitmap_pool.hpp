/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#include <SupportDefs.h>
#include <libbeezer/newgui.hpp>

#include <filesystem>
#include <memory>
#include <vector>

namespace beezer_app {

// NewGUI port: the icons are SVGs, drawn by NewGUI's vector icon renderer.
// Beezer's own come from the directory set_icon_directory() names
// (beezer/data/icons/beezer, converted from the Icon-O-Matic files in Icons/;
// Haiku's version had them as HVIF resources), the icons of file types from
// Haiku's set NewGUI knows (gfx::IconUtils::get_type_icon()). The bitmaps are shared
// (std::shared_ptr) by everyone who shows them.

using SharedBitmap = std::shared_ptr<const gfx::Bitmap>;

class BitmapPool {
 public:
  BitmapPool();
  ~BitmapPool();
  BitmapPool(const BitmapPool&) = delete;
  BitmapPool& operator=(const BitmapPool&) = delete;
  BitmapPool(BitmapPool&&) = delete;
  BitmapPool& operator=(BitmapPool&&) = delete;

  static SharedBitmap load_system_vector(const char* mimestring, int width,
                                         int height);
  static SharedBitmap load_app_vector(const char* resource, int width,
                                      int height);

  // Where Beezer's own icons are; by default "icons/beezer" in data_directory()
  // of the executable's directory
  // The pool that exists (there is one at a time), nullptr while there is
  // none (NewGUI port: Haiku's version had the global _glob_bitmap_pool)
  static BitmapPool* current();

  static void set_icon_directory(const std::filesystem::path& directory);
  static std::filesystem::path icon_directory();

  // Where the files Beezer loads are (icons/beezer, icons/haiku, images, docs)
  // for an executable in the given directory: beside it in the build tree,
  // otherwise where the installation puts them relative to it
  // (BEEZER_DATA_FROM_PROGRAM, "../share/beezer"), so an installed Beezer can
  // be moved
  static std::filesystem::path data_directory(
      const std::filesystem::path& executable_directory);

  std::vector<SharedBitmap> icon_list;
  SharedBitmap folder_bmp, executable_bmp, audio_bmp, html_bmp, text_bmp,
      archive_bmp, package_bmp, image_bmp, pdf_bmp, source_bmp, tbar_new_bmp,
      tbar_open_bmp, tbar_open_recent_bmp, tbar_prefs_bmp, tbar_tools_bmp,
      tbar_search_disabled_bmp, tbar_search_bmp, tbar_extract_disabled_bmp,
      tbar_extract_bmp, tbar_view_disabled_bmp, tbar_view_bmp,
      tbar_add_disabled_bmp, tbar_add_bmp, tbar_delete_disabled_bmp,
      tbar_delete_bmp, small_app_icon, large_app_icon;
};

}  // namespace beezer_app
