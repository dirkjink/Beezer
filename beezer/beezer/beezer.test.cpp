/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer's application with its windows: a new archive is created from the save
// dialog and the add dialog (answered by the headless platform, as the system's
// dialogs would).

#include <beezer/beezer.hpp>

#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/private/ui_test.hpp>

#include <Directory.h>
#include <Entry.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/platform/HeadlessPlatform.hpp>
#include <libngui/test/Driver.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <regex>
#include <string>
#include <thread>
#include <vector>

#include <stdlib.h>

namespace {

using namespace ngui;
using namespace ngui::test;

std::string Shell(const std::string& command) {
  std::string output;
  if (FILE* pipe = popen((command + " 2>&1").c_str(), "r")) {
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
      output += buffer;
    }
    pclose(pipe);
  }
  return output;
}

TEST(BeezerAppTest, NamesItselfToTheDesktop) {
  // What is tested: Beezer's application, made and given NewGUI's headless
  // platform (as main()
  //   gives it the SDL platform).
  // Success criteria: The platform has the name "Beezer", the version
  // BEEZER_VERSION and the ID
  //   BEEZER_APP_ID (io.github.dirkjink.Beezer).
  // Why it matters: The desktop finds Beezer's desktop file, its name and icon,
  // for its windows
  //   and notifications by this ID (Wayland's app_id, X11's WM_CLASS); with
  //   another one the windows show with a generic icon, apart from the launcher
  //   (data/desktop/README.md).
  TempDirectory temp;
  ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
  beezer_test::SetUpNewGui();

  platform::AppMetadata metadata;
  {
    Beezer app;
    Driver driver(app);
    metadata = driver.Platform().AppMetadata();
  }

  EXPECT_EQ(metadata.name, "Beezer");
  EXPECT_EQ(metadata.version, BEEZER_VERSION);
  EXPECT_EQ(metadata.id, BEEZER_APP_ID);
  EXPECT_EQ(std::string(BEEZER_APP_ID), "io.github.dirkjink.Beezer");
  unsetenv("XDG_CONFIG_HOME");
}

TEST(BeezerAppTest, WritesItsSettingsWhenItGoes) {
  // What is tested: Beezer's application, run on NewGUI's headless platform,
  // with a value set
  //   in its preferences (_prefs_misc), then destroyed.
  // Success criteria: The value is in Beezer/misc_settings of the settings
  // folder, and the
  //   global preferences have let go of their files (Location() is null).
  // Why it matters: Haiku's Beezer left the writing to the destructors of the
  // global
  //   preferences, after main(). On Linux they write through the storage kit's
  //   statics, which may be destroyed before them: the settings came out of
  //   freed memory, and Beezer crashed or hung as it ended (one run in ten,
  //   after SIGTERM as after closing its last window).
  TempDirectory temp;
  ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
  beezer_test::SetUpNewGui();

  {
    Beezer app;
    Driver driver(app);
    ASSERT_TRUE(driver.WaitForIdle().has_value());
    (void)_prefs_misc.SetString("test", "kept");
  }

  EXPECT_EQ(_prefs_misc.Location(), nullptr);
  EXPECT_EQ(_prefs_windows.Location(), nullptr);
  Preferences written(temp.Child("config/Beezer").c_str(), "misc_settings");
  EXPECT_EQ(written.GetString("test", ""), "kept");
  written.SetLocation("");
  unsetenv("XDG_CONFIG_HOME");
}

TEST(BeezerAppTest, CreatesAnArchiveFromTheDialogs) {
  // What is tested: Beezer's whole application: New (M_FILE_NEW) with the save
  // and the open
  //   dialog answered by NewGUI's headless platform, as the system's dialogs
  //   would answer.
  // Success criteria: backup.zip is created with one.txt and two.txt and shown
  // in one window
  //   titled backup.zip, which closes when the application quits; there were
  //   exactly two dialogs: a save dialog with the title S_CREATE_PANEL_TITLE, a
  //   location with Untitled.zip and at least five filters, among them "zip",
  //   all in the form SDL takes, then an open dialog for many files.
  // Why it matters: On Linux a new archive goes through the system's file
  // dialogs instead of
  //   Haiku's file panels; a wrong dialog kind, missing type filters or a lost
  //   answer would make New a dead end. A filter "*.zip" did: SDL refused it,
  //   and New opened no dialog.
  if (Shell("command -v zip && command -v unzip").find("unzip") ==
      std::string::npos) {
    GTEST_SKIP() << "zip and unzip are missing";
  }

  // Given: the settings in a folder of the test, two files to add
  TempDirectory temp;
  ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
  ASSERT_EQ(create_directory(temp.Child("source").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
  std::ofstream(temp.Child("source/one.txt")) << "one\n";
  std::ofstream(temp.Child("source/two.txt")) << "two\n";
  beezer_test::SetUpNewGui();

  std::mutex lock;
  std::vector<platform::FileDialogSpec> dialogs;
  {
    Beezer app;
    (void)_prefs_misc.SetString(kPfDefaultArk, "zip");
    (void)_prefs_extract.SetBool(kPfOpen, false);
    Driver driver(app);
    driver.Platform().SetFileDialogAnswer(
        [&](const platform::FileDialogSpec& spec)
            -> platform::FileDialogResult {
          std::lock_guard<std::mutex> locker(lock);
          dialogs.push_back(spec);
          if (spec.kind == platform::FileDialogSpec::Kind::Save) {
            return std::vector<std::string>{temp.Child("backup")};
          }
          return std::vector<std::string>{temp.Child("source/one.txt"),
                                          temp.Child("source/two.txt")};
        });
    ASSERT_TRUE(driver.WaitForIdle().has_value());

    // When: New, as the startup window's button and the menu ask for it
    ASSERT_TRUE(AppMessenger().SendMessage(M_FILE_NEW).has_value());

    // Then: the archive has the files, its window shows them under its name
    bool created = false;
    for (int i = 0; i < 1000 && !created; i++) {
      (void)driver.WaitForIdle();
      created = Shell("unzip -Z1 '" + temp.Child("backup.zip") + "'")
                        .find("two.txt") != std::string::npos &&
                driver.Window("backup.zip").IsValid();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_TRUE(created);
    const std::string listing =
        Shell("unzip -Z1 '" + temp.Child("backup.zip") + "'");
    EXPECT_NE(listing.find("one.txt"), std::string::npos) << listing;
    EXPECT_EQ(Shell("unzip -p '" + temp.Child("backup.zip") + "' two.txt"),
              "two\n");
    EXPECT_EQ(app.CountMainWindows(), 1);

    // the application quits with its window, which must be gone before the
    // driver
    WindowRef window = driver.Window("backup.zip");
    ASSERT_TRUE(AppMessenger().SendMessage(kQuitRequested).has_value());
    EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
  }

  std::lock_guard<std::mutex> locker(lock);
  ASSERT_EQ(dialogs.size(), 2u);
  EXPECT_EQ(dialogs[0].kind, platform::FileDialogSpec::Kind::Save);
  EXPECT_EQ(dialogs[0].title, str(S_CREATE_PANEL_TITLE));
  EXPECT_NE(dialogs[0].location.find("Untitled.zip"), std::string::npos)
      << dialogs[0].location;
  EXPECT_GE(dialogs[0].filters.size(), 5u) << "a filter for each archive type";
  // the patterns as SDL's dialogs take them (SDL's validate_list()): extensions
  // of letters, digits, "-", "_" and ".", separated by ";", or "*"; SDL refuses
  // any other pattern, and no dialog opens
  const std::regex sdlPattern("\\*|[A-Za-z0-9._-]+(;[A-Za-z0-9._-]+)*");
  for (const auto& [name, pattern] : dialogs[0].filters) {
    EXPECT_TRUE(std::regex_match(pattern, sdlPattern))
        << name << ": " << pattern;
  }
  EXPECT_TRUE(std::ranges::any_of(dialogs[0].filters, [](const auto& filter) {
    return filter.second == "zip";
  }));
  EXPECT_EQ(dialogs[1].kind, platform::FileDialogSpec::Kind::Open);
  EXPECT_TRUE(dialogs[1].many);
  unsetenv("XDG_CONFIG_HOME");
}

}  // namespace
