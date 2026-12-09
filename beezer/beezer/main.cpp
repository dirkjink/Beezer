/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the BSD-3-Clause License, as Beezer.
 */

// NewGUI port: Beezer's main() (Haiku's was at the end of beezer.cpp). It sets
// NewGUI up as an application needs it: Skia draws, the bundled fonts with the
// system's for what they lack shape the text, lunasvg draws the icons (Haiku's
// from icons/haiku, Beezer's from icons/beezer, beside the program or in
// share/beezer of its installation), SDL3 opens the windows
// (NGUI_PLATFORM=headless runs it without a screen).

#include <beezer/beezer.hpp>
#include <beezer/bitmap_pool.hpp>

#include <libngui/IconUtils.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/gfx/BackendRegistry.hpp>
#include <libngui/gfx/SkiaBackend.hpp>
#include <libngui/platform/PlatformRegistry.hpp>
#include <libngui/platform/SdlPlatform.hpp>
#include <libngui/svg/LunaSvgRenderer.hpp>
#include <libngui/text/FontSource.hpp>
#include <libngui/text/FontTextSystem.hpp>

#include <cstdio>

int main(int argc, char** argv) {
  using namespace beezer_app;

  gfx::SkiaBackend::Register(gfx::BackendRegistry::Default());

  auto fonts = text::FontTextSystem::Create(text::SystemFontSource());
  if (!fonts.has_value()) {
    std::fprintf(stderr, "%s\n", fonts.error().message.c_str());
    return 1;
  }
  TextSystem::SetDefault(fonts->get());

  const svg::LunaSvgRenderer icons;
  VectorIconRenderer::SetDefault(&icons);
  BIconUtils::SetSystemIconDirectory(
      BitmapPool::icon_directory().parent_path() / "haiku");

  (void)platform::SdlPlatform::Register(platform::PlatformRegistry::Default());
  int result = 1;
  {
    Beezer app(argc, argv);
    if (auto used = app.UsePlatform(std::string_view()); !used.has_value()) {
      std::fprintf(stderr, "%s\n", used.error().message.c_str());
      return 1;
    }
    result = app.Run();
  }

  VectorIconRenderer::SetDefault(nullptr);
  TextSystem::SetDefault(nullptr);
  return result;
}
