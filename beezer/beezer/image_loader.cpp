/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/image_loader.hpp>

#include <beezer/bitmap_pool.hpp>

#include <SupportDefs.h>
#include <png.h>
#include <libngui/Bitmap.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>

namespace beezer_app {

namespace {

std::mutex directory_lock;
std::filesystem::path cached_image_directory;

}  // namespace

std::shared_ptr<BBitmap> load_png(const std::filesystem::path& path) {
  png_image image;
  std::memset(&image, 0, sizeof(image));
  image.version = PNG_IMAGE_VERSION;
  if (png_image_begin_read_from_file(&image, path.c_str()) == 0) {
    return nullptr;
  }

  // B, G, R, A in memory: NewGUI's RGBA32, as Haiku's B_RGBA32
  image.format = PNG_FORMAT_BGRA;
  auto bitmap = std::make_shared<BBitmap>(gfx::Rect{.x0 = 0,
                                                    .y0 = 0,
                                                    .x1 = (float)image.width,
                                                    .y1 = (float)image.height},
                                          BColorSpace::RGBA32);
  if (!bitmap->InitCheck().has_value()) {
    png_image_free(&image);
    return nullptr;
  }

  std::span<uint8> const bits = bitmap->Bits();
  if (png_image_finish_read(&image, nullptr, bits.data(), bitmap->BytesPerRow(),
                            nullptr) == 0) {
    return nullptr;
  }
  return bitmap;
}

std::filesystem::path image_directory() {
  std::lock_guard<std::mutex> const locker(directory_lock);
  if (cached_image_directory.empty()) {
    cached_image_directory =
        BitmapPool::icon_directory().parent_path().parent_path() / "images";
  }
  return cached_image_directory;
}

void set_image_directory(const std::filesystem::path& directory) {
  std::lock_guard<std::mutex> const locker(directory_lock);
  cached_image_directory = directory;
}

}  // namespace beezer_app
