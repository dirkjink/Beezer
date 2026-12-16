/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <beezer/namespaces.hpp>

#include <libbeezer/newgui.hpp>

#include <filesystem>
#include <memory>

namespace beezer_app {

// NewGUI port: Haiku's version took its pictures from the resources with
// BTranslationUtils, which NewGUI has no counterpart of (it can draw bitmaps,
// not read image files). The PNGs are files now (data/images, extracted from
// Beezer.rdef), read with libpng into a bitmap with alpha (RGBA, not
// premultiplied); nullptr if the file is missing or no PNG.
std::shared_ptr<gfx::Bitmap> load_png(const std::filesystem::path& path);

// The directory of the pictures: "images" beside the executable, or what
// set_image_directory() set
std::filesystem::path image_directory();
void set_image_directory(const std::filesystem::path& directory);

}  // namespace beezer_app
