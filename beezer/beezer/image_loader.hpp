/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <libbeezer/newgui.hpp>

#include <filesystem>
#include <memory>

// NewGUI port: Haiku's version took its pictures from the resources with
// BTranslationUtils, which NewGUI has no counterpart of (it can draw bitmaps,
// not read image files). The PNGs are files now (data/images, extracted from
// Beezer.rdef), read with libpng into a bitmap with alpha (RGBA, not
// premultiplied); nullptr if the file is missing or no PNG.
std::shared_ptr<BBitmap> LoadPng(const std::filesystem::path& path);

// The directory of the pictures: "images" beside the executable, or what
// SetImageDirectory() set
std::filesystem::path ImageDirectory();
void SetImageDirectory(const std::filesystem::path& directory);
