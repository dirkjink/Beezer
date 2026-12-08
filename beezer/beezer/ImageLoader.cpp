/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/ImageLoader.hpp>

#include <libngui/Bitmap.hpp>

#include <png.h>

#include <cstring>
#include <mutex>
#include <vector>

#include <beezer/BitmapPool.hpp>


namespace {


std::mutex sDirectoryLock;
std::filesystem::path sDirectory;


} // namespace


std::shared_ptr<BBitmap>
LoadPng(const std::filesystem::path& path)
{
    png_image image;
    std::memset(&image, 0, sizeof(image));
    image.version = PNG_IMAGE_VERSION;
    if (png_image_begin_read_from_file(&image, path.c_str()) == 0)
        return nullptr;

    // B, G, R, A in memory: NewGUI's RGBA32, as Haiku's B_RGBA32
    image.format = PNG_FORMAT_BGRA;
    auto bitmap = std::make_shared<BBitmap>(gfx::Rect{0, 0, (float)image.width, (float)image.height},
                                            BColorSpace::RGBA32);
    if (!bitmap->InitCheck().has_value())
    {
        png_image_free(&image);
        return nullptr;
    }

    std::span<uint8> bits = bitmap->Bits();
    if (png_image_finish_read(&image, NULL, bits.data(), bitmap->BytesPerRow(), NULL) == 0)
        return nullptr;
    return bitmap;
}


std::filesystem::path
ImageDirectory()
{
    std::lock_guard<std::mutex> locker(sDirectoryLock);
    if (sDirectory.empty())
        sDirectory = BitmapPool::IconDirectory().parent_path().parent_path() / "images";
    return sDirectory;
}


void
SetImageDirectory(const std::filesystem::path& directory)
{
    std::lock_guard<std::mutex> locker(sDirectoryLock);
    sDirectory = directory;
}
