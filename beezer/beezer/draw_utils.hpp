/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <beezer/namespaces.hpp>

#include <libbeezer/newgui.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>

#include <cmath>
#include <cstdint>

namespace beezer_app {

// NewGUI port: what Beezer's views drew with Haiku's BView (StrokeLine(),
// AddLine(), colors with a few added to each component), for NewGUI's canvas.

// A line one pixel wide from (x0, y0) to (x1, y1), both pixels included,
// horizontal or vertical
inline void draw_pixel_line(gfx::Canvas& canvas, float x0, float y0, float x1,
                            float y1, const gfx::Color& color) {
  canvas.FillRect({.x0 = std::fmin(x0, x1),
                   .y0 = std::fmin(y0, y1),
                   .x1 = std::fmax(x0, x1) + 1,
                   .y1 = std::fmax(y0, y1) + 1},
                  gfx::Paint{.color = color});
}

// The outline of the pixels from (x0, y0) to (x1, y1), both corners included
// (Haiku's StrokeRect() of an inclusive rectangle)
inline void draw_pixel_rect(gfx::Canvas& canvas, float x0, float y0, float x1,
                            float y1, const gfx::Color& color) {
  draw_pixel_line(canvas, x0, y0, x1, y0, color);
  draw_pixel_line(canvas, x0, y1, x1, y1, color);
  draw_pixel_line(canvas, x0, y0, x0, y1, color);
  draw_pixel_line(canvas, x1, y0, x1, y1, color);
}

// \a color with \a delta added to red, green and blue, kept within 0 and 255
// (Haiku's code added to the components of an rgb_color)
inline gfx::Color offset_color(const gfx::Color& color, int delta) {
  auto channel = [delta](float value) {
    return (std::uint8_t)std::lround(
        std::fmin(std::fmax((value * 255.0F) + (float)delta, 0.0F), 255.0F));
  };
  return gfx::Color::FromRgba8(channel(color.r), channel(color.g),
                               channel(color.b),
                               (std::uint8_t)std::lround(color.a * 255.0F));
}

}  // namespace beezer_app
