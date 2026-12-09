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

// The directory of the images, found on first use, and its lock
struct ImageDirectory {
  std::mutex lock;
  std::filesystem::path path;
};

ImageDirectory& image_directory_state() {
  static ImageDirectory state;
  return state;
}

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

  const std::span<uint8> bits = bitmap->Bits();
  if (png_image_finish_read(&image, nullptr, bits.data(), bitmap->BytesPerRow(),
                            nullptr) == 0) {
    return nullptr;
  }
  return bitmap;
}

std::filesystem::path image_directory() {
  ImageDirectory& state = image_directory_state();
  const std::lock_guard<std::mutex> locker(state.lock);
  if (state.path.empty()) {
    state.path =
        BitmapPool::icon_directory().parent_path().parent_path() / "images";
  }
  return state.path;
}

void set_image_directory(const std::filesystem::path& directory) {
  ImageDirectory& state = image_directory_state();
  const std::lock_guard<std::mutex> locker(state.lock);
  state.path = directory;
}

}  // namespace beezer_app
