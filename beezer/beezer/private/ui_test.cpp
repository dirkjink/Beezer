/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/private/ui_test.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/image_loader.hpp>

#include <libngui/Application.hpp>
#include <libngui/IconUtils.hpp>
#include <libngui/Message.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/gfx/BackendRegistry.hpp>
#include <libngui/gfx/SkiaBackend.hpp>
#include <libngui/svg/LunaSvgRenderer.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>
#include <libngui/text/FontTextSystem.hpp>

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
    ngui::gfx::SkiaBackend::Register(ngui::gfx::BackendRegistry::Default());

    // for the life of the process, as in Beezer's main()
    static const std::unique_ptr<ngui::text::FontTextSystem> fonts =
        std::move(*ngui::text::FontTextSystem::CreateBundled());
    ngui::TextSystem::SetDefault(fonts.get());
    static const ngui::svg::LunaSvgRenderer icons;
    ngui::VectorIconRenderer::SetDefault(&icons);

    ngui::BIconUtils::SetSystemIconDirectory(BEEZER_HAIKU_ICONS_DIR);
    BitmapPool::set_icon_directory(BEEZER_ICONS_DIR);
    set_image_directory(BEEZER_IMAGES_DIR);
  });
}

}  // namespace

void set_up_new_gui() { set_up_once(); }

ngui::test::SnapshotOptions window_snapshot() {
  ngui::test::SnapshotOptions options;
  options.look = "be";
  options.backend = "skia";
  options.tolerance = ngui::test::Tolerance::Text();
  return options;
}

bool wait_until_closed(const ngui::test::WindowRef& window) {
  for (int i = 0; i < 500 && window.IsValid(); i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return !window.IsValid();
}

UiEnvironment::UiEnvironment() {
  set_up_once();
  glob_bitmap_pool = new BitmapPool();
}

UiEnvironment::~UiEnvironment() {
  delete glob_bitmap_pool;
  glob_bitmap_pool = nullptr;
}

RecordingApp::RecordingApp()
    : ngui::BApplication("application/x-vnd.Ram-Beezer-test") {}

void RecordingApp::MessageReceived(ngui::BMessage* message) {
  {
    const std::lock_guard<std::mutex> locker(lock_);
    messages_.push_back(*message);
  }
  ngui::BApplication::MessageReceived(message);
}

std::vector<std::uint32_t> RecordingApp::commands() const {
  const std::lock_guard<std::mutex> locker(lock_);
  std::vector<std::uint32_t> commands;
  commands.reserve(messages_.size());
  for (const ngui::BMessage& message : messages_) {
    commands.push_back(message.what);
  }
  return commands;
}

std::vector<ngui::BMessage> RecordingApp::messages() const {
  const std::lock_guard<std::mutex> locker(lock_);
  return messages_;
}

}  // namespace beezer_app::details
