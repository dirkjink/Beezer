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
#include <Errors.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/messenger.hpp>
#include <libngui/platform/extension/platform.hpp>
#include <libngui/platform/headless_platform.hpp>
#include <libngui/test/driver.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <regex>
#include <string>
#include <thread>
#include <vector>

#include <stdio.h>  // NOLINT(modernize-deprecated-headers): POSIX's pclose(), popen()
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's setenv(), unsetenv()

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;

std::string shell(const std::string& command) {
  std::string output;
  if (FILE* pipe = popen((command + " 2>&1").c_str(), "r")) {
    std::array<char, 256> buffer{};
    while (fgets(buffer.data(), sizeof(buffer), pipe) != nullptr) {
      output += buffer.data();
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
  const details::TempDirectory temp;
  ASSERT_EQ(create_directory(temp.child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.child("config").c_str(), 1);
  details::set_up_new_gui();

  platform::extension::AppMetadata metadata;
  {
    Beezer app;
    const Driver driver(app);
    metadata = driver.platform().app_metadata();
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
  //   global preferences have let go of their files (location() is null).
  // Why it matters: Haiku's Beezer left the writing to the destructors of the
  // global
  //   preferences, after main(). On Linux they write through the storage kit's
  //   statics, which may be destroyed before them: the settings came out of
  //   freed memory, and Beezer crashed or hung as it ended (one run in ten,
  //   after SIGTERM as after closing its last window).
  const details::TempDirectory temp;
  ASSERT_EQ(create_directory(temp.child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.child("config").c_str(), 1);
  details::set_up_new_gui();

  {
    Beezer app;
    Driver driver(app);
    ASSERT_TRUE(driver.wait_for_idle().has_value());
    (void)prefs_misc().set_string("test", "kept");
  }

  EXPECT_EQ(prefs_misc().location(), nullptr);
  EXPECT_EQ(prefs_windows().location(), nullptr);
  Preferences written(temp.child("config/Beezer").c_str(), "misc_settings");
  EXPECT_EQ(written.get_string("test", ""), "kept");
  written.set_location("");
  unsetenv("XDG_CONFIG_HOME");
}

TEST(BeezerAppTest, CreatesAnArchiveFromTheDialogs) {
  // What is tested: Beezer's whole application: New (msg_file_new) with the
  // save and the open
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
  if (shell("command -v zip && command -v unzip").find("unzip") ==
      std::string::npos) {
    GTEST_SKIP() << "zip and unzip are missing";
  }

  // Given: the settings in a folder of the test, two files to add
  details::TempDirectory temp;
  ASSERT_EQ(create_directory(temp.child("config").c_str(), 0755), B_OK);
  ASSERT_EQ(create_directory(temp.child("source").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.child("config").c_str(), 1);
  std::ofstream(temp.child("source/one.txt")) << "one\n";
  std::ofstream(temp.child("source/two.txt")) << "two\n";
  details::set_up_new_gui();

  std::mutex lock;
  std::vector<platform::extension::FileDialogSpec> dialogs;
  {
    Beezer app;
    (void)prefs_misc().set_string(pf_default_ark, "zip");
    (void)prefs_extract().set_bool(pf_open, false);
    Driver driver(app);
    driver.platform().set_file_dialog_answer(
        [&](const platform::extension::FileDialogSpec& spec)
            -> platform::extension::FileDialogResult {
          const std::lock_guard<std::mutex> locker(lock);
          dialogs.push_back(spec);
          if (spec.kind == platform::extension::FileDialogSpec::Kind::save) {
            return std::vector<std::string>{temp.child("backup")};
          }
          return std::vector<std::string>{temp.child("source/one.txt"),
                                          temp.child("source/two.txt")};
        });
    ASSERT_TRUE(driver.wait_for_idle().has_value());

    // When: New, as the startup window's button and the menu ask for it
    ASSERT_TRUE(app_messenger().send_message(msg_file_new).has_value());

    // Then: the archive has the files, its window shows them under its name
    bool created = false;
    for (int i = 0; i < 1000 && !created; i++) {
      (void)driver.wait_for_idle();
      created = shell("unzip -Z1 '" + temp.child("backup.zip") + "'")
                        .find("two.txt") != std::string::npos &&
                driver.window("backup.zip").is_valid();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_TRUE(created);
    const std::string listing =
        shell("unzip -Z1 '" + temp.child("backup.zip") + "'");
    EXPECT_NE(listing.find("one.txt"), std::string::npos) << listing;
    EXPECT_EQ(shell("unzip -p '" + temp.child("backup.zip") + "' two.txt"),
              "two\n");
    EXPECT_EQ(app.count_main_windows(), 1);

    // the application quits with its window, which must be gone before the
    // driver
    const WindowRef window = driver.window("backup.zip");
    ASSERT_TRUE(app_messenger().send_message(msg_quit_requested).has_value());
    EXPECT_TRUE(details::wait_until_closed(window));
  }

  const std::lock_guard<std::mutex> locker(lock);
  ASSERT_EQ(dialogs.size(), 2U);
  EXPECT_EQ(dialogs[0].kind, platform::extension::FileDialogSpec::Kind::save);
  EXPECT_EQ(dialogs[0].title, str(s_create_panel_title));
  EXPECT_NE(dialogs[0].location.find("Untitled.zip"), std::string::npos)
      << dialogs[0].location;
  EXPECT_GE(dialogs[0].filters.size(), 5U) << "a filter for each archive type";
  // the patterns as SDL's dialogs take them (SDL's validate_list()): extensions
  // of letters, digits, "-", "_" and ".", separated by ";", or "*"; SDL refuses
  // any other pattern, and no dialog opens
  const std::regex sdl_pattern("\\*|[A-Za-z0-9._-]+(;[A-Za-z0-9._-]+)*");
  for (const auto& [name, pattern] : dialogs[0].filters) {
    EXPECT_TRUE(std::regex_match(pattern, sdl_pattern))
        << name << ": " << pattern;
  }
  EXPECT_TRUE(std::ranges::any_of(dialogs[0].filters, [](const auto& filter) {
    return filter.second == "zip";
  }));
  EXPECT_EQ(dialogs[1].kind, platform::extension::FileDialogSpec::Kind::open);
  EXPECT_TRUE(dialogs[1].many);
  unsetenv("XDG_CONFIG_HOME");
}

}  // namespace

}  // namespace beezer_app
