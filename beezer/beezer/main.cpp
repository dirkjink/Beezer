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

#include <libngui/gfx/backend_registry.hpp>
#include <libngui/gfx/icon_utils.hpp>
#include <libngui/gfx/skia_backend.hpp>
#include <libngui/platform/platform_registry.hpp>
#include <libngui/platform/sdl_platform.hpp>
#include <libngui/svg/lunasvg_renderer.hpp>
#include <libngui/text/font_source.hpp>
#include <libngui/text/font_text_system.hpp>
#include <libngui/text/text_system.hpp>

#include <cstdio>

int main(int argc, char** argv) {
  using namespace beezer_app;

  (void)gfx::SkiaBackend::add_to_registry(gfx::BackendRegistry::get_default());

  auto fonts = text::FontTextSystem::create(text::system_font_source());
  if (!fonts.has_value()) {
    std::fputs((fonts.error().message + '\n').c_str(), stderr);
    return 1;
  }
  text::TextSystem::set_default(fonts->get());

  const svg::LunaSvgRenderer icons;
  gfx::VectorIconRenderer::set_default(&icons);
  gfx::IconUtils::set_system_icon_directory(
      BitmapPool::icon_directory().parent_path() / "haiku");

  (void)platform::SdlPlatform::add_to_registry(
      platform::PlatformRegistry::get_default());
  int result = 1;
  {
    Beezer app(argc, argv);
    if (auto used = app.use_platform(std::string_view()); !used.has_value()) {
      std::fputs((used.error().message + '\n').c_str(), stderr);
      return 1;
    }
    result = app.run();
  }

  gfx::VectorIconRenderer::set_default(nullptr);
  text::TextSystem::set_default(nullptr);
  return result;
}
