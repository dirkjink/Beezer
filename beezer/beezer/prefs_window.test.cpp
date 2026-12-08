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

#include <Directory.h>
#include <gtest/gtest.h>
#include <libngui/AppDefs.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Message.hpp>
#include <libngui/View.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;

class PrefsWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    SetSettingsDirectory(fTemp.Path().c_str());
    for (Preferences* prefs :
         {&_prefs_extract, &_prefs_add, &_prefs_state, &_prefs_windows,
          &_prefs_paths, &_prefs_recent, &_prefs_interface, &_prefs_misc}) {
      prefs->MakeEmpty();
    }
    (void)_prefs_windows.SetBool(kPfPrefsWnd, false);
  }

  void TearDown() override { SetSettingsDirectory(NULL); }

  WindowRef Open() {
    auto window = std::make_unique<PrefsWindow>();
    window->Show();
    (void)BLooper::Run(std::move(window));
    EXPECT_TRUE(fDriver.WaitForIdle().has_value());
    return fDriver.Window(str(S_PREFERENCES_TITLE));
  }

  void ShowPage(WindowRef& window, int32 index) {
    (void)window.Find("PrefsWindow:listView")
        .With<BListView>([index](BListView& list) {
          list.Select(index);
          return true;
        });
    EXPECT_TRUE(fDriver.WaitForIdle().has_value());
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  Driver fDriver{fApp};
  TempDirectory fTemp;
};

TEST_F(PrefsWindowTest, ShowsEachPage) {
  // What is tested: Each of the eight pages of the preferences window, selected
  // in its list. Success criteria: Each page matches its snapshot
  // "PrefsWindow_<page>"; the window closes on
  //   request.
  // Why it matters: The pages hold many controls, laid out by the port with
  // NewGUI; a snapshot
  //   catches controls that overlap, are cut off or are missing.
  WindowRef window = Open();
  ASSERT_TRUE(window.IsValid());
  const char* pages[] = {"Extract", "Add",    "State",     "Windows",
                         "Paths",   "Recent", "Interface", "Misc"};
  for (int32 i = 0; i < 8; i++) {
    ShowPage(window, i);
    EXPECT_IMAGE_SNAPSHOT(window, std::string("PrefsWindow_") + pages[i],
                          beezer_test::WindowSnapshot());
  }
  ASSERT_TRUE(window.PlatformWindow()->RequestClose().has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
}

TEST_F(PrefsWindowTest, SavesAndTellsTheApplication) {
  // What is tested: Unchecking "open the folder after extracting" on the
  // Extract page and saving. Success criteria: The checkbox is on at first;
  // after Save the window closes, the preference
  //   kPfOpen is false and the application receives M_CLOSE_PREFS.
  // Why it matters: A change the user saved must reach the preferences Beezer
  // works with, and the
  //   application must learn that the window is gone so that it can open it
  //   again.
  WindowRef window = Open();
  ASSERT_TRUE(window.IsValid());
  ViewRef openFolder = window.Find("PrefsViewExtract:openFolderChk");
  EXPECT_EQ(
      openFolder.With<BCheckBox>([](BCheckBox& box) { return box.Value(); })
          .value_or(-1),
      kControlOn);

  ASSERT_TRUE(fDriver.Click(openFolder).has_value());
  ASSERT_TRUE(fDriver.Click(window.Find("PrefsWindow:saveBtn")).has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
  EXPECT_FALSE(_prefs_extract.FindBoolDef(kPfOpen, true));
  const std::vector<uint32> commands = fApp.Commands();
  EXPECT_NE(std::find(commands.begin(), commands.end(), (uint32)M_CLOSE_PREFS),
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
  WindowRef window = Open();
  ViewRef openFolder = window.Find("PrefsViewExtract:openFolderChk");
  ASSERT_TRUE(fDriver.Click(openFolder).has_value());
  EXPECT_EQ(
      openFolder.With<BCheckBox>([](BCheckBox& box) { return box.Value(); })
          .value_or(-1),
      kControlOff);

  // Revert loads the page's settings again (the button of the page shown)
  ViewRef revert = window.FindIf([](BView& view) {
    return view.Name() == "PrefsView:defaultBtn" && view.Parent() != nullptr &&
           !view.Parent()->IsHidden();
  });
  ASSERT_TRUE(revert.IsValid());
  ASSERT_TRUE(fDriver.Click(revert).has_value());
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());
  EXPECT_EQ(
      openFolder.With<BCheckBox>([](BCheckBox& box) { return box.Value(); })
          .value_or(-1),
      kControlOn);

  // Discard keeps the settings as they were
  ASSERT_TRUE(fDriver.Click(openFolder).has_value());
  ASSERT_TRUE(fDriver.Click(window.Find("PrefsWindow:discardBtn")).has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
  EXPECT_TRUE(_prefs_extract.FindBoolDef(kPfOpen, true));
}

}  // namespace
