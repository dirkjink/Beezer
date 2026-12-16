/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The window Beezer greets with when it starts without an archive: a heading, a
// line and five buttons with Beezer's icons (new, open, open recent, tools,
// preferences) that ask the application.

#include <beezer/startup_window.hpp>

#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/private/ui_test.hpp>
#include <beezer/recent_mgr.hpp>

#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/looper.hpp>
#include <libngui/platform/headless_platform.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using details::RecordingApp;
using details::UiEnvironment;

bool contains(const std::vector<uint32>& commands, uint32 command) {
  return std::ranges::find(commands, command) != commands.end();
}

class StartupWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    prefs_windows().make_empty();
    prefs_misc().make_empty();
  }

  // Opens the startup window as Beezer does when it starts.
  void open() {
    auto window = std::make_unique<StartupWindow>(&recent_, true);
    ASSERT_TRUE(window->wants_to_show());
    window->show();
    window_ = *Looper::run(std::move(window));
    ASSERT_TRUE(driver_.wait_for_idle().has_value());
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
  RecentMgr recent_{10, nullptr, rit_file, false};
  Messenger window_;
};

TEST_F(StartupWindowTest, ShowsHeadingAndButtons) {
  // What is tested: The startup window with its heading and the buttons New,
  // Open, Open recent,
  //   Tools and Preferences.
  // Success criteria: Each view exists, is visible and wider than 20 pixels;
  // the window matches
  //   the snapshot "StartupWindow".
  // Why it matters: It is the first window Beezer shows when started without an
  // archive; with a
  //   button missing or its icon not loaded, users could not reach the commands
  //   from it.
  open();
  const WindowRef window = driver_.window("Beezer");
  ASSERT_TRUE(window.is_valid());
  for (const char* name : {"StartupWindow:HeadingView", "StartupWindow:New",
                           "StartupWindow:Open", "StartupWindow:OpenRecent",
                           "StartupWindow:Tools", "StartupWindow:Prefs"}) {
    const ViewRef view = window.find(name);
    ASSERT_TRUE(view.is_valid()) << name;
    EXPECT_TRUE(view.is_visible()) << name;
    const std::optional<gfx::Rect> frame = view.frame();
    ASSERT_TRUE(frame.has_value()) << name;
    // NOLINTNEXTLINE(bugprone-unchecked-optional-access): asserted above
    EXPECT_GT(frame->width(), 20) << name;
  }

  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(window, "StartupWindow",
                                details::window_snapshot());
}

TEST_F(StartupWindowTest, ButtonsAskTheApplication) {
  // What is tested: Clicks on the startup window's New, Open and Preferences
  // buttons. Success criteria: The application receives msg_file_new,
  // msg_file_open and msg_edit_preferences. Why it matters: The buttons only
  // ask the application, which does the work; a button that sent
  //   nothing would be dead.
  open();
  const WindowRef window = driver_.window("Beezer");
  ASSERT_TRUE(driver_.click(window.find("StartupWindow:New")).has_value());
  ASSERT_TRUE(driver_.click(window.find("StartupWindow:Open")).has_value());
  ASSERT_TRUE(driver_.click(window.find("StartupWindow:Prefs")).has_value());
  ASSERT_TRUE(driver_.wait_for_idle().has_value());

  const std::vector<uint32> commands = app_.commands();
  EXPECT_TRUE(contains(commands, msg_file_new));
  EXPECT_TRUE(contains(commands, msg_file_open));
  EXPECT_TRUE(contains(commands, msg_edit_preferences));
}

TEST_F(StartupWindowTest, ClosingTellsTheApplicationAndKeepsTheFrame) {
  // What is tested: Closing the startup window through the platform window.
  // Success criteria: The window closes, the application receives
  // msg_close_startup, and the
  //   window's frame is saved in the preferences with its width.
  // Why it matters: The application keeps track of its windows and must hear
  // that this one is
  //   gone; the saved frame makes the window come back where the user left it.
  open();
  const WindowRef window = driver_.window("Beezer");
  const gfx::Rect frame = window.frame();
  ASSERT_TRUE(window.platform_window()->request_close().has_value());
  ASSERT_TRUE(driver_.wait_for_idle().has_value());

  EXPECT_TRUE(details::wait_until_closed(window));
  EXPECT_TRUE(contains(app_.commands(), msg_close_startup));
  auto saved = prefs_windows().find_rect(pf_welcome_wnd_frame);
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->width(), frame.width());
}

TEST_F(StartupWindowTest, StartupActionOpensInstead) {
  // What is tested: The startup window with the startup action "Open an
  // archive" (kPfStartup 2)
  //   in the preferences.
  // Success criteria: The window does not want to show, and running it asks the
  // application to
  //   open (msg_file_open).
  // Why it matters: Users who chose to start with the open dialog must get it
  // instead of the
  //   startup window.

  // "Open an archive" as what Beezer does when it starts
  (void)prefs_misc().set_int8(pf_startup, 2);
  auto window = std::make_unique<StartupWindow>(&recent_, true);
  EXPECT_FALSE(window->wants_to_show());
  const Messenger hidden = *Looper::run(std::move(window));
  ASSERT_TRUE(driver_.wait_for_idle().has_value());
  EXPECT_TRUE(contains(app_.commands(), msg_file_open));
}

}  // namespace

}  // namespace beezer_app
