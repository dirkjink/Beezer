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

#include <libbeezer/newgui.hpp>
#include <libngui/gfx/color.hpp>

namespace beezer_app {

// NewGUI port: NewGUI's colors (gfx::Color) instead of Haiku's rgb_color
inline constexpr gfx::Color background_color =
    gfx::Color::from_rgba8(216, 216, 216, 255);
inline constexpr gfx::Color toolbar_back_color =
    gfx::Color::from_rgba8(222, 222, 222, 255);
inline constexpr gfx::Color highlight_gray =
    gfx::Color::from_rgba8(225, 225, 225, 255);
inline constexpr gfx::Color dark_gray_color =
    gfx::Color::from_rgba8(107, 107, 107, 255);
inline constexpr gfx::Color active_select_color =
    gfx::Color::from_rgba8(215, 230, 255, 255);
inline constexpr gfx::Color active_fore_color =
    gfx::Color::from_rgba8(0, 0, 0, 255);
inline constexpr gfx::Color inactive_select_color =
    gfx::Color::from_rgba8(215, 230, 255, 255);
inline constexpr gfx::Color inactive_fore_color =
    gfx::Color::from_rgba8(0, 0, 0, 255);
inline constexpr gfx::Color white_color =
    gfx::Color::from_rgba8(255, 255, 255, 255);
inline constexpr gfx::Color black_color = gfx::Color::from_rgba8(0, 0, 0, 255);
inline constexpr gfx::Color startup_main_heading =
    gfx::Color::from_rgba8(60, 80, 180, 255);
inline constexpr gfx::Color about_main_heading =
    gfx::Color::from_rgba8(0, 0, 192, 255);
inline constexpr gfx::Color about_sub_heading =
    gfx::Color::from_rgba8(152, 0, 0, 255);
inline constexpr gfx::Color progress_color =
    gfx::Color::from_rgba8(95, 140, 206, 255);
inline constexpr gfx::Color deep_blue_color =
    gfx::Color::from_rgba8(0, 0, 180, 255);
inline constexpr gfx::Color orange_color =
    gfx::Color::from_rgba8(255, 190, 0, 255);
inline constexpr gfx::Color deep_red_color =
    gfx::Color::from_rgba8(180, 0, 0, 255);

const float ui_margin = 5, toolbar_width = 44, infobar_height = 25,
            button_height = 25, button_width = 76, progressbar_height = 15;

}  // namespace beezer_app
