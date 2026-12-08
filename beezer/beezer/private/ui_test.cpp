/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/private/ui_test.hpp>

#include <beezer/bitmap_pool.hpp>
#include <beezer/image_loader.hpp>

#include <libngui/IconUtils.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/gfx/BackendRegistry.hpp>
#include <libngui/gfx/SkiaBackend.hpp>
#include <libngui/svg/LunaSvgRenderer.hpp>
#include <libngui/text/FontTextSystem.hpp>

#include <chrono>
#include <cstdlib>
#include <memory>
#include <thread>

namespace beezer_test {

namespace {

void SetUpOnce() {
  static std::once_flag once;
  std::call_once(once, []() {
    ngui::gfx::SkiaBackend::Register(ngui::gfx::BackendRegistry::Default());

    // for the life of the process, as in Beezer's main()
    static std::unique_ptr<ngui::text::FontTextSystem> fonts =
        std::move(*ngui::text::FontTextSystem::CreateBundled());
    ngui::TextSystem::SetDefault(fonts.get());
    static const ngui::svg::LunaSvgRenderer icons;
    ngui::VectorIconRenderer::SetDefault(&icons);

    ngui::BIconUtils::SetSystemIconDirectory(BEEZER_HAIKU_ICONS_DIR);
    BitmapPool::SetIconDirectory(BEEZER_ICONS_DIR);
    SetImageDirectory(BEEZER_IMAGES_DIR);
  });
}

}  // namespace

void SetUpNewGui() { SetUpOnce(); }

ngui::test::SnapshotOptions WindowSnapshot() {
  ngui::test::SnapshotOptions options;
  options.look = "be";
  options.backend = "skia";
  options.tolerance = ngui::test::Tolerance::Text();
  return options;
}

bool WaitUntilClosed(const ngui::test::WindowRef& window) {
  for (int i = 0; i < 500 && window.IsValid(); i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return !window.IsValid();
}

UiEnvironment::UiEnvironment() {
  SetUpOnce();
  _glob_bitmap_pool = new BitmapPool();
}

UiEnvironment::~UiEnvironment() {
  delete _glob_bitmap_pool;
  _glob_bitmap_pool = nullptr;
}

RecordingApp::RecordingApp()
    : ngui::BApplication("application/x-vnd.Ram-Beezer-test") {}

void RecordingApp::MessageReceived(ngui::BMessage* message) {
  {
    std::lock_guard<std::mutex> locker(fLock);
    fMessages.push_back(*message);
  }
  ngui::BApplication::MessageReceived(message);
}

std::vector<std::uint32_t> RecordingApp::Commands() const {
  std::lock_guard<std::mutex> locker(fLock);
  std::vector<std::uint32_t> commands;
  commands.reserve(fMessages.size());
  for (const ngui::BMessage& message : fMessages) {
    commands.push_back(message.what);
  }
  return commands;
}

std::vector<ngui::BMessage> RecordingApp::Messages() const {
  std::lock_guard<std::mutex> locker(fLock);
  return fMessages;
}

}  // namespace beezer_test
