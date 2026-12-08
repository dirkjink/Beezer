/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The about window: Beezer's picture with the credits scrolling over it, closed
// by a click or a key.

#include <beezer/about_window.hpp>

#include <beezer/lang_strings.hpp>
#include <beezer/private/ui_test.hpp>

#include <gtest/gtest.h>
#include <libngui/Window.hpp>
#include <libngui/platform/HeadlessPlatform.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <algorithm>
#include <chrono>
#include <memory>

namespace {

using namespace ngui;
using namespace ngui::test;
using namespace std::chrono_literals;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;

class AboutWindowTest : public testing::Test {
 protected:
  void Open() {
    auto window = std::make_unique<AboutWindow>("2026-12-01");
    window->Show();
    fWindow = *BLooper::Run(std::move(window));
    ASSERT_TRUE(fDriver.WaitForIdle().has_value());
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  Driver fDriver{fApp};
  BMessenger fWindow;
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
  Open();
  WindowRef window = fDriver.Window(str(S_ABOUT_TITLE));
  ASSERT_TRUE(window.IsValid());
  EXPECT_EQ(window.Frame().Width(), 320);

  ViewRef credits = window.Find("AboutWindow:CreditsView");
  ASSERT_TRUE(credits.IsValid());
  EXPECT_NE(credits.Text().find("2026-12-01"), std::string::npos);
  EXPECT_NE(credits.Text().find("Version " BEEZER_VERSION), std::string::npos)
      << "the version is the project's, as the release tag checks it";
  EXPECT_NE(credits.Text().find(str(S_ABOUT_CREDITS)), std::string::npos);

  EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow", beezer_test::WindowSnapshot());

  // the credits come up from the bottom, their headings in color
  ASSERT_TRUE(fDriver.Advance(std::chrono::microseconds(K_SCROLL_DELAY) * 150)
                  .has_value());
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());
  EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow_scrolled",
                        beezer_test::WindowSnapshot());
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
  Open();
  WindowRef window = fDriver.Window(str(S_ABOUT_TITLE));
  ViewRef credits = window.Find("AboutWindow:CreditsView");
  float before = -1, after = -1;
  ASSERT_TRUE(
      credits.Run([&](BView& view) { before = view.Bounds().y0; }).has_value());

  // one pixel per step of the runner (K_SCROLL_DELAY)
  ASSERT_TRUE(fDriver.Advance(std::chrono::microseconds(K_SCROLL_DELAY) * 10)
                  .has_value());
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());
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
  Open();
  WindowRef window = fDriver.Window(str(S_ABOUT_TITLE));
  // the window closes when the button goes down, so the release that follows
  // may find it gone already (then ClickAt() reports an error)
  (void)fDriver.ClickAt(window, {160, 60});
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());

  EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
  const std::vector<uint32> commands = fApp.Commands();
  EXPECT_NE(std::find(commands.begin(), commands.end(), (uint32)M_CLOSE_ABOUT),
            commands.end());
}

}  // namespace
