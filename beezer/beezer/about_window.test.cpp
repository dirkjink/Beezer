/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The about window: Beezer's picture with the credits scrolling over it, closed
// by a click or a key.

#include <beezer/about_window.hpp>

#include <beezer/lang_strings.hpp>
#include <beezer/private/ui_test.hpp>

#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libngui/Looper.hpp>
#include <libngui/View.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using namespace std::chrono_literals;
using details::RecordingApp;
using details::UiEnvironment;

class AboutWindowTest : public testing::Test {
 protected:
  void open() {
    auto window = std::make_unique<AboutWindow>("2026-12-01");
    window->Show();
    window_ = *BLooper::Run(std::move(window));
    ASSERT_TRUE(driver_.WaitForIdle().has_value());
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
  BMessenger window_;
};

TEST_F(AboutWindowTest, ShowsPictureAndCredits) {
  // What is tested: The about window, opened with the date "2026-12-01" on
  // NewGUI's headless
  //   platform.
  // Success criteria: The window is 320 wide; its credits view holds the date,
  // the project's
  //   version (CMakeLists.txt) and the credits text; it matches the snapshot
  //   "AboutWindow" and, after 150 scroll steps, "AboutWindow_scrolled" (the
  //   credits come up from the bottom, their headings in color).
  // Why it matters: The about window is all drawing (picture, scrolling colored
  // text); only a
  //   snapshot shows that the port draws it in Be's look as Haiku's Beezer did.
  open();
  WindowRef const window = driver_.Window(str(s_about_title));
  ASSERT_TRUE(window.IsValid());
  EXPECT_EQ(window.Frame().Width(), 320);

  ViewRef const credits = window.Find("AboutWindow:CreditsView");
  ASSERT_TRUE(credits.IsValid());
  EXPECT_NE(credits.Text().find("2026-12-01"), std::string::npos);
  EXPECT_NE(credits.Text().find("Version " BEEZER_VERSION), std::string::npos)
      << "the version is the project's, as the release tag checks it";
  EXPECT_NE(credits.Text().find(str(s_about_credits)), std::string::npos);

  EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow", details::window_snapshot());

  // the credits come up from the bottom, their headings in color
  ASSERT_TRUE(driver_.Advance(std::chrono::microseconds(K_SCROLL_DELAY) * 150)
                  .has_value());
  ASSERT_TRUE(driver_.WaitForIdle().has_value());
  EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow_scrolled",
                        details::window_snapshot());
}

TEST_F(AboutWindowTest, CreditsScroll) {
  // What is tested: The scrolling of the credits view, driven by the test's
  // clock
  //   (Driver::Advance()).
  // Success criteria: After ten steps of K_SCROLL_DELAY the view's bounds have
  // moved down by
  //   exactly 10 pixels, one per step.
  // Why it matters: The scrolling runs on a message runner; if the port's
  // runner fired at another
  //   rate or not at all, the credits would jump or stand still.
  open();
  WindowRef const window = driver_.Window(str(s_about_title));
  ViewRef const credits = window.Find("AboutWindow:CreditsView");
  float before = -1;
  float after = -1;
  ASSERT_TRUE(
      credits.Run([&](BView& view) { before = view.Bounds().y0; }).has_value());

  // one pixel per step of the runner (K_SCROLL_DELAY)
  ASSERT_TRUE(driver_.Advance(std::chrono::microseconds(K_SCROLL_DELAY) * 10)
                  .has_value());
  ASSERT_TRUE(driver_.WaitForIdle().has_value());
  ASSERT_TRUE(
      credits.Run([&](BView& view) { after = view.Bounds().y0; }).has_value());
  EXPECT_EQ(after - before, 10);
}

TEST_F(AboutWindowTest, ClickCloses) {
  // What is tested: A mouse click into the about window.
  // Success criteria: The window closes and the application receives
  // M_CLOSE_ABOUT. Why it matters: A click is how the user dismisses the about
  // window, and the application must
  //   be told it is gone so that it can show it again.
  open();
  WindowRef const window = driver_.Window(str(s_about_title));
  // the window closes when the button goes down, so the release that follows
  // may find it gone already (then ClickAt() reports an error)
  (void)driver_.ClickAt(window, {.x = 160, .y = 60});
  ASSERT_TRUE(driver_.WaitForIdle().has_value());

  EXPECT_TRUE(details::wait_until_closed(window));
  const std::vector<uint32> commands = app_.commands();
  EXPECT_NE(std::ranges::find(commands, (uint32)M_CLOSE_ABOUT), commands.end());
}

}  // namespace

}  // namespace beezer_app
