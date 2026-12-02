/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the BSD-3-Clause License, as Beezer.
 */

// NewGUI port: Beezer's main() (Haiku's was at the end of Beezer.cpp). It sets NewGUI up as an
// application needs it: Skia draws, the bundled fonts with the system's for what they lack shape
// the text, lunasvg draws the icons (Haiku's from icons/haiku, Beezer's from icons/beezer, beside
// the program or in share/beezer of its installation), SDL3 opens the windows
// (NGUI_PLATFORM=headless runs it without a screen).

#include <ngui/IconUtils.h>
#include <ngui/gfx/BackendRegistry.h>
#include <ngui/gfx/SkiaBackend.h>
#include <ngui/platform/SdlPlatform.h>
#include <ngui/svg/LunaSvgRenderer.h>
#include <ngui/text/FontSource.h>
#include <ngui/text/FontTextSystem.h>

#include <SDL3/SDL_init.h>

#include <cstdio>

#include "Beezer.h"
#include "BitmapPool.h"


int main(int argc, char** argv)
{
    using namespace ngui;

    gfx::SkiaBackend::Register(gfx::BackendRegistry::Default());

    auto fonts = text::FontTextSystem::Create(text::SystemFontSource());
    if (!fonts.has_value())
    {
        std::fprintf(stderr, "%s\n", fonts.error().message.c_str());
        return 1;
    }
    TextSystem::SetDefault(fonts->get());

    const svg::LunaSvgRenderer icons;
    VectorIconRenderer::SetDefault(&icons);
    BIconUtils::SetSystemIconDirectory(BitmapPool::IconDirectory().parent_path() / "haiku");

    // The desktop finds Beezer's desktop file and icon for its windows by this ID (Wayland's
    // app_id, X11's WM_CLASS); without it SDL takes the program's name. NewGUI does not pass one
    // on yet (README.md, "Was der Port in NewGUI findet").
    (void)SDL_SetAppMetadata("Beezer", BEEZER_VERSION, BEEZER_APP_ID);
    (void)platform::SdlPlatform::Register(platform::PlatformRegistry::Default());
    int result = 1;
    {
        Beezer app(argc, argv);
        if (auto used = app.UsePlatform(std::string_view()); !used.has_value())
        {
            std::fprintf(stderr, "%s\n", used.error().message.c_str());
            return 1;
        }
        result = app.Run();
    }

    VectorIconRenderer::SetDefault(nullptr);
    TextSystem::SetDefault(nullptr);
    return result;
}
