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

#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/Window.hpp>
#include <libngui/platform/HeadlessPlatform.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <algorithm>
#include <memory>
#include <optional>

namespace {

using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;

bool Contains(const std::vector<uint32>& commands, uint32 command) {
  return std::find(commands.begin(), commands.end(), command) != commands.end();
}

class StartupWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    _prefs_windows.MakeEmpty();
    _prefs_misc.MakeEmpty();
  }

  // Opens the startup window as Beezer does when it starts.
  void Open() {
    auto window = std::make_unique<StartupWindow>(&fRecent, true);
    ASSERT_TRUE(window->WantsToShow());
    window->Show();
    fWindow = *BLooper::Run(std::move(window));
    ASSERT_TRUE(fDriver.WaitForIdle().has_value());
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  Driver fDriver{fApp};
  RecentMgr fRecent{10, nullptr, ritFile, false};
  BMessenger fWindow;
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
  Open();
  WindowRef window = fDriver.Window("Beezer");
  ASSERT_TRUE(window.IsValid());
  for (const char* name : {"StartupWindow:HeadingView", "StartupWindow:New",
                           "StartupWindow:Open", "StartupWindow:OpenRecent",
                           "StartupWindow:Tools", "StartupWindow:Prefs"}) {
    ViewRef view = window.Find(name);
    ASSERT_TRUE(view.IsValid()) << name;
    EXPECT_TRUE(view.IsVisible()) << name;
    const std::optional<gfx::Rect> frame = view.Frame();
    ASSERT_TRUE(frame.has_value()) << name;
    // NOLINTNEXTLINE(bugprone-unchecked-optional-access): asserted above
    EXPECT_GT(frame->Width(), 20) << name;
  }

  EXPECT_IMAGE_SNAPSHOT(window, "StartupWindow", beezer_test::WindowSnapshot());
}

TEST_F(StartupWindowTest, ButtonsAskTheApplication) {
  // What is tested: Clicks on the startup window's New, Open and Preferences
  // buttons. Success criteria: The application receives M_FILE_NEW, M_FILE_OPEN
  // and M_EDIT_PREFERENCES. Why it matters: The buttons only ask the
  // application, which does the work; a button that sent
  //   nothing would be dead.
  Open();
  WindowRef window = fDriver.Window("Beezer");
  ASSERT_TRUE(fDriver.Click(window.Find("StartupWindow:New")).has_value());
  ASSERT_TRUE(fDriver.Click(window.Find("StartupWindow:Open")).has_value());
  ASSERT_TRUE(fDriver.Click(window.Find("StartupWindow:Prefs")).has_value());
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());

  const std::vector<uint32> commands = fApp.Commands();
  EXPECT_TRUE(Contains(commands, M_FILE_NEW));
  EXPECT_TRUE(Contains(commands, M_FILE_OPEN));
  EXPECT_TRUE(Contains(commands, M_EDIT_PREFERENCES));
}

TEST_F(StartupWindowTest, ClosingTellsTheApplicationAndKeepsTheFrame) {
  // What is tested: Closing the startup window through the platform window.
  // Success criteria: The window closes, the application receives
  // M_CLOSE_STARTUP, and the
  //   window's frame is saved in the preferences with its width.
  // Why it matters: The application keeps track of its windows and must hear
  // that this one is
  //   gone; the saved frame makes the window come back where the user left it.
  Open();
  WindowRef window = fDriver.Window("Beezer");
  const gfx::Rect frame = window.Frame();
  ASSERT_TRUE(window.PlatformWindow()->RequestClose().has_value());
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());

  EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
  EXPECT_TRUE(Contains(fApp.Commands(), M_CLOSE_STARTUP));
  auto saved = _prefs_windows.FindRect(kPfWelcomeWndFrame);
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->Width(), frame.Width());
}

TEST_F(StartupWindowTest, StartupActionOpensInstead) {
  // What is tested: The startup window with the startup action "Open an
  // archive" (kPfStartup 2)
  //   in the preferences.
  // Success criteria: The window does not want to show, and running it asks the
  // application to
  //   open (M_FILE_OPEN).
  // Why it matters: Users who chose to start with the open dialog must get it
  // instead of the
  //   startup window.

  // "Open an archive" as what Beezer does when it starts
  (void)_prefs_misc.SetInt8(kPfStartup, 2);
  auto window = std::make_unique<StartupWindow>(&fRecent, true);
  EXPECT_FALSE(window->WantsToShow());
  const BMessenger hidden = *BLooper::Run(std::move(window));
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());
  EXPECT_TRUE(Contains(fApp.Commands(), M_FILE_OPEN));
}

}  // namespace
