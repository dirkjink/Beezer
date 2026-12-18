/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/private/ui_test.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/image_loader.hpp>

#include <libngui/application.hpp>
#include <libngui/gfx/backend_registry.hpp>
#include <libngui/gfx/icon_utils.hpp>
#include <libngui/gfx/skia_backend.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/svg/lunasvg_renderer.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>
#include <libngui/text/font_text_system.hpp>
#include <libngui/text/text_system.hpp>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace beezer_app::details {

namespace {

void set_up_once() {
  static std::once_flag once;
  std::call_once(once, []() {
    (void)ngui::gfx::SkiaBackend::add_to_registry(
        ngui::gfx::BackendRegistry::get_default());

    // for the life of the process, as in Beezer's main()
    static const std::unique_ptr<ngui::text::FontTextSystem> fonts =
        std::move(*ngui::text::FontTextSystem::create_bundled());
    ngui::text::TextSystem::set_default(fonts.get());
    static const ngui::svg::LunaSvgRenderer icons;
    ngui::gfx::VectorIconRenderer::set_default(&icons);

    ngui::gfx::IconUtils::set_system_icon_directory(BEEZER_HAIKU_ICONS_DIR);
    BitmapPool::set_icon_directory(BEEZER_ICONS_DIR);
    set_image_directory(BEEZER_IMAGES_DIR);
  });
}

}  // namespace

void set_up_new_gui() { set_up_once(); }

ngui::test::SnapshotOptions window_snapshot() {
  ngui::test::SnapshotOptions options;
  options.look = "be";
  // NewGUI keeps a look's references per color scheme (be/light/, be/dark/)
  options.scheme = ngui::look::Palette::current().is_dark() ? "dark" : "light";
  options.backend = "skia";
  options.tolerance = ngui::test::Tolerance::text();
  return options;
}

bool wait_until_closed(const ngui::test::WindowRef& window) {
  for (int i = 0; i < 500 && window.is_valid(); i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return !window.is_valid();
}

UiEnvironment::UiEnvironment() {
  set_up_once();
  bitmap_pool_ = std::make_unique<BitmapPool>();
}

RecordingApp::RecordingApp()
    : ngui::Application("application/x-vnd.Ram-Beezer-test") {}

void RecordingApp::message_received(ngui::Message* message) {
  {
    const std::lock_guard<std::mutex> locker(lock_);
    messages_.push_back(*message);
  }
  ngui::Application::message_received(message);
}

std::vector<std::uint32_t> RecordingApp::commands() const {
  const std::lock_guard<std::mutex> locker(lock_);
  std::vector<std::uint32_t> commands;
  commands.reserve(messages_.size());
  for (const ngui::Message& message : messages_) {
    commands.push_back(message.what);
  }
  return commands;
}

std::vector<ngui::Message> RecordingApp::messages() const {
  const std::lock_guard<std::mutex> locker(lock_);
  return messages_;
}

}  // namespace beezer_app::details
