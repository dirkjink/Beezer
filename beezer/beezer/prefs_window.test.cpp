/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The preferences window: its pages (each in a snapshot), saving, reverting a
// page, and telling the application when it closes.

#include <beezer/prefs_window.hpp>

#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/private/ui_test.hpp>

#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libngui/looper.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/list_view.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using details::RecordingApp;
using details::UiEnvironment;

class PrefsWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    set_settings_directory(temp_.path().c_str());
    for (Preferences* prefs :
         {&prefs_extract(), &prefs_add(), &prefs_state(), &prefs_windows(),
          &prefs_paths(), &prefs_recent(), &prefs_interface(), &prefs_misc()}) {
      prefs->make_empty();
    }
    (void)prefs_windows().set_bool(pf_prefs_wnd, false);
  }

  void TearDown() override { set_settings_directory(nullptr); }

  WindowRef open() {
    auto window = std::make_unique<PrefsWindow>();
    window->show();
    (void)Looper::run(std::move(window));
    EXPECT_TRUE(driver_.wait_for_idle().has_value());
    return driver_.window(str(s_preferences_title));
  }

  void show_page(WindowRef& window, int32 index) {
    (void)window.find("PrefsWindow:listView")
        .with<widgets::ListView>([index](widgets::ListView& list) {
          list.select(index);
          return true;
        });
    EXPECT_TRUE(driver_.wait_for_idle().has_value());
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
  details::TempDirectory temp_;
};

TEST_F(PrefsWindowTest, ShowsEachPage) {
  // What is tested: Each of the eight pages of the preferences window, selected
  // in its list. Success criteria: Each page matches its snapshot
  // "PrefsWindow_<page>"; the window closes on
  //   request.
  // Why it matters: The pages hold many controls, laid out by the port with
  // NewGUI; a snapshot
  //   catches controls that overlap, are cut off or are missing.
  WindowRef window = open();
  ASSERT_TRUE(window.is_valid());
  const auto pages =
      std::to_array<const char*>({"Extract", "Add", "State", "Windows", "Paths",
                                  "Recent", "Interface", "Misc"});
  for (int32 i = 0; i < 8; i++) {
    show_page(window, i);
    LIBNGUI_EXPECT_IMAGE_SNAPSHOT(
        window, std::string("PrefsWindow_") + pages[static_cast<size_t>(i)],
        details::window_snapshot());
  }
  ASSERT_TRUE(window.platform_window()->request_close().has_value());
  EXPECT_TRUE(details::wait_until_closed(window));
}

TEST_F(PrefsWindowTest, SavesAndTellsTheApplication) {
  // What is tested: Unchecking "open the folder after extracting" on the
  // Extract page and saving. Success criteria: The checkbox is on at first;
  // after Save the window closes, the preference
  //   kPfOpen is false and the application receives msg_close_prefs.
  // Why it matters: A change the user saved must reach the preferences Beezer
  // works with, and the
  //   application must learn that the window is gone so that it can open it
  //   again.
  const WindowRef window = open();
  ASSERT_TRUE(window.is_valid());
  const ViewRef open_folder = window.find("PrefsViewExtract:openFolderChk");
  EXPECT_EQ(open_folder
                .with<widgets::CheckBox>(
                    [](widgets::CheckBox& box) { return box.value(); })
                .value_or(-1),
            widgets::control_on);

  ASSERT_TRUE(driver_.click(open_folder).has_value());
  ASSERT_TRUE(driver_.click(window.find("PrefsWindow:saveBtn")).has_value());
  EXPECT_TRUE(details::wait_until_closed(window));
  EXPECT_FALSE(prefs_extract().find_bool_def(pf_open, true));
  const std::vector<uint32> commands = app_.commands();
  EXPECT_NE(std::ranges::find(commands, (uint32)msg_close_prefs),
            commands.end());
}

TEST_F(PrefsWindowTest, RevertsAPageAndDiscards) {
  // What is tested: The Revert button of the page shown, and Discard, after
  // unchecking "open the
  //   folder after extracting".
  // Success criteria: Revert turns the checkbox on again; after unchecking once
  // more, Discard
  //   closes the window and kPfOpen stays true.
  // Why it matters: Revert and Discard are the user's way back; a change that
  // slipped into the
  //   preferences anyway would alter Beezer's behavior against their will.
  const WindowRef window = open();
  const ViewRef open_folder = window.find("PrefsViewExtract:openFolderChk");
  ASSERT_TRUE(driver_.click(open_folder).has_value());
  EXPECT_EQ(open_folder
                .with<widgets::CheckBox>(
                    [](widgets::CheckBox& box) { return box.value(); })
                .value_or(-1),
            widgets::control_off);

  // Revert loads the page's settings again (the button of the page shown)
  const ViewRef revert = window.find_if([](View& view) {
    return view.name() == "PrefsView:defaultBtn" && view.parent() != nullptr &&
           !view.parent()->is_hidden();
  });
  ASSERT_TRUE(revert.is_valid());
  ASSERT_TRUE(driver_.click(revert).has_value());
  ASSERT_TRUE(driver_.wait_for_idle().has_value());
  EXPECT_EQ(open_folder
                .with<widgets::CheckBox>(
                    [](widgets::CheckBox& box) { return box.value(); })
                .value_or(-1),
            widgets::control_on);

  // Discard keeps the settings as they were
  ASSERT_TRUE(driver_.click(open_folder).has_value());
  ASSERT_TRUE(driver_.click(window.find("PrefsWindow:discardBtn")).has_value());
  EXPECT_TRUE(details::wait_until_closed(window));
  EXPECT_TRUE(prefs_extract().find_bool_def(pf_open, true));
}

}  // namespace

}  // namespace beezer_app
