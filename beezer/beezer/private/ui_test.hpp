/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

// What the tests of Beezer's windows share: NewGUI set up as Beezer's main()
// sets it up (Skia, the bundled fonts so that text measures the same
// everywhere, lunasvg for the icons, Haiku's icons and Beezer's own from the
// source tree), and an application that records the messages it gets.

#include <beezer/namespaces.hpp>

#include <libngui/Application.hpp>
#include <libngui/Message.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <cstdint>
#include <mutex>
#include <vector>

namespace beezer_app::details {

// The snapshot options of Beezer's windows: Be's look, drawn by Skia, with the
// tolerance for text
ngui::test::SnapshotOptions window_snapshot();

// Waits until \a window has closed: the driver's WaitForIdle() returns once the
// window's loop has ended, while its platform window closes at the end of
// BWindow's destructor.
bool wait_until_closed(const ngui::test::WindowRef& window);

// Sets NewGUI up once per process as Beezer's main() does (for a test with
// Beezer's application, which makes the bitmap pool itself).
void set_up_new_gui();

// Sets NewGUI up once per process and makes the global bitmap pool for the
// test.
class UiEnvironment {
 public:
  UiEnvironment();
  ~UiEnvironment();

  UiEnvironment(const UiEnvironment&) = delete;
  UiEnvironment& operator=(const UiEnvironment&) = delete;
  UiEnvironment(UiEnvironment&&) = delete;
  UiEnvironment& operator=(UiEnvironment&&) = delete;

 private:
  ngui::test::TestEnvironment environment_;
};

// An application that keeps the commands of the messages sent to it.
class RecordingApp : public ngui::BApplication {
 public:
  RecordingApp();

  void MessageReceived(ngui::BMessage* message) override;

  std::vector<std::uint32_t> commands() const;
  std::vector<ngui::BMessage> messages() const;

 private:
  mutable std::mutex lock_;
  std::vector<ngui::BMessage> messages_;
};

}  // namespace beezer_app::details
