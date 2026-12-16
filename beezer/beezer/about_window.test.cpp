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
#include <libngui/looper.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>
#include <libngui/view.hpp>

#include <algorithm>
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
    window->show();
    window_ = *Looper::run(std::move(window));
    ASSERT_TRUE(driver_.wait_for_idle().has_value());
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
  Messenger window_;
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
  const WindowRef window = driver_.window(str(s_about_title));
  ASSERT_TRUE(window.is_valid());
  EXPECT_EQ(window.frame().width(), 320);

  const ViewRef credits = window.find("AboutWindow:CreditsView");
  ASSERT_TRUE(credits.is_valid());
  EXPECT_NE(credits.text().find("2026-12-01"), std::string::npos);
  EXPECT_NE(credits.text().find("Version " BEEZER_VERSION), std::string::npos)
      << "the version is the project's, as the release tag checks it";
  EXPECT_NE(credits.text().find(str(s_about_credits)), std::string::npos);

  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow",
                                details::window_snapshot());

  // the credits come up from the bottom, their headings in color
  ASSERT_TRUE(driver_.advance(scroll_delay * 150).has_value());
  ASSERT_TRUE(driver_.wait_for_idle().has_value());
  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow_scrolled",
                                details::window_snapshot());
}

TEST_F(AboutWindowTest, CreditsScroll) {
  // What is tested: The scrolling of the credits view, driven by the test's
  // clock
  //   (Driver::Advance()).
  // Success criteria: After ten steps of scroll_delay the view's bounds have
  // moved down by
  //   exactly 10 pixels, one per step.
  // Why it matters: The scrolling runs on a message runner; if the port's
  // runner fired at another
  //   rate or not at all, the credits would jump or stand still.
  open();
  const WindowRef window = driver_.window(str(s_about_title));
  const ViewRef credits = window.find("AboutWindow:CreditsView");
  float before = -1;
  float after = -1;
  ASSERT_TRUE(
      credits.run([&](View& view) { before = view.bounds().y0; }).has_value());

  // one pixel per step of the runner (scroll_delay)
  ASSERT_TRUE(driver_.advance(scroll_delay * 10).has_value());
  ASSERT_TRUE(driver_.wait_for_idle().has_value());
  ASSERT_TRUE(
      credits.run([&](View& view) { after = view.bounds().y0; }).has_value());
  EXPECT_EQ(after - before, 10);
}

TEST_F(AboutWindowTest, ClickCloses) {
  // What is tested: A mouse click into the about window.
  // Success criteria: The window closes and the application receives
  // msg_close_about. Why it matters: A click is how the user dismisses the
  // about window, and the application must
  //   be told it is gone so that it can show it again.
  open();
  const WindowRef window = driver_.window(str(s_about_title));
  // the window closes when the button goes down, so the release that follows
  // may find it gone already (then click_at() reports an error)
  (void)Driver::click_at(window, {160, 60});
  ASSERT_TRUE(driver_.wait_for_idle().has_value());

  EXPECT_TRUE(details::wait_until_closed(window));
  const std::vector<uint32> commands = app_.commands();
  EXPECT_NE(std::ranges::find(commands, (uint32)msg_close_about),
            commands.end());
}

}  // namespace

}  // namespace beezer_app
