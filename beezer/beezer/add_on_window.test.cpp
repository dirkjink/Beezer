/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// QuickCreate: an archive of the files given (Haiku's Tracker add-on, "beezer
// --create" here), in their folder; without files the window waits for files
// dropped on it.

#include <beezer/add_on_window.hpp>

#include <beezer/app_constants.hpp>
#include <beezer/beezer.hpp>
#include <beezer/beezer_string_view.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/private/ui_test.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/text_field.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <stdio.h>  // NOLINT(modernize-deprecated-headers): POSIX's pclose(), popen()
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's setenv(), unsetenv()

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using details::RecordingApp;
using details::UiEnvironment;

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

bool has_zip() {
  return shell("command -v zip && command -v unzip").find("unzip") !=
         std::string::npos;
}

class AddOnWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    if (!has_zip()) {
      GTEST_SKIP() << "zip and unzip are missing";
    }

    for (Preferences* prefs :
         {&prefs_state(), &prefs_windows(), &prefs_extract(), &prefs_add(),
          &prefs_paths(), &prefs_misc(), &prefs_interface()}) {
      prefs->make_empty();
    }
    (void)prefs_misc().set_string(pf_default_ark, "zip");
    ASSERT_EQ(create_directory(temp_.child("settings").c_str(), 0755), B_OK);
    set_settings_directory(temp_.child("settings").c_str());

    ASSERT_EQ(create_directory(temp_.child("source/a").c_str(), 0755), B_OK);
    ASSERT_EQ(create_directory(temp_.child("source/b").c_str(), 0755), B_OK);
    std::ofstream(temp_.child("source/one.txt")) << "one\n";
    std::ofstream(temp_.child("source/two.txt")) << "two\n";
    std::ofstream(temp_.child("source/a/three.txt")) << "three\n";
    std::ofstream(temp_.child("source/b/four.txt")) << "four\n";
  }

  void TearDown() override {
    if (window_.is_valid()) {
      (void)messenger_.send_message(msg_quit_requested);
      (void)details::wait_until_closed(window_);
    }
    set_settings_directory(nullptr);
  }

  void open(const std::vector<std::string>& paths) {
    auto window = std::make_unique<AddOnWindow>(paths);
    window->show();
    messenger_ = *Looper::run(std::move(window));
    window_ = driver_.window(str(s_ta_title));
    ASSERT_TRUE(window_.is_valid());
  }

  bool wait_for(const std::function<bool()>& condition) {
    for (int i = 0; i < 1000; i++) {
      (void)driver_.wait_for_idle();
      if (condition()) {
        return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
  }

  std::string file_name() {
    std::string name;
    (void)window_.find("AddOnWindow:fileName")
        .with<widgets::TextField>([&name](widgets::TextField& control) {
          name = std::string(control.text());
          return true;
        });
    return name;
  }

  void set_file_name(const std::string& name) {
    (void)window_.find("AddOnWindow:fileName")
        .with<widgets::TextField>([&name](widgets::TextField& control) {
          control.set_text(name);
          return true;
        });
    ASSERT_TRUE(messenger_.send_message(msg_filename_changed).has_value());
    (void)driver_.wait_for_idle();
  }

  std::string status() {
    std::string text;
    (void)window_.find("AddOnWindow:StatusStr")
        .with<BeezerStringView>([&text](BeezerStringView& view) {
          text = view.text();
          return true;
        });
    return text;
  }

  // Creates the archive and waits until the window is gone.
  void create() {
    ASSERT_TRUE(
        driver_.click(window_.find("AddOnWindow:CreateBtn")).has_value());
    ASSERT_TRUE(details::wait_until_closed(window_)) << status();
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
  details::TempDirectory temp_;
  Messenger messenger_;
  WindowRef window_;
};

TEST_F(AddOnWindowTest, CreatesAnArchiveOfTheFilesInTheirFolder) {
  // What is tested: The QuickCreate window (AddOnWindow) for two files of one
  // folder, with zip as
  //   the default type, creating the archive with its Create button.
  // Success criteria: The suggested name is <folder>/Archive.zip and the status
  // "ready"; the
  //   window matches the snapshot "AddOnWindow" (with the name "/Archive.zip");
  //   after Create the window closes, the archive holds exactly one.txt and
  //   two.txt with their content, and the application gets msg_close_addon.
  // Why it matters: QuickCreate replaces Haiku's Tracker add-on ("beezer
  // --create"); a wrong
  //   name, folder or content would put an unexpected archive next to the
  //   user's files.
  open({temp_.child("source/one.txt"), temp_.child("source/two.txt")});
  EXPECT_EQ(file_name(), temp_.child("source/Archive.zip"));
  EXPECT_EQ(status(), str(s_ta_ready));

  // the window, with a name that is the same everywhere
  set_file_name("/Archive.zip");
  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(window_, "AddOnWindow",
                                details::window_snapshot());
  set_file_name(temp_.child("source/Archive.zip"));

  create();
  const std::string listing =
      shell("unzip -Z1 '" + temp_.child("source/Archive.zip") + "'");
  EXPECT_EQ(listing, "one.txt\ntwo.txt\n");
  EXPECT_EQ(
      shell("unzip -p '" + temp_.child("source/Archive.zip") + "' two.txt"),
      "two\n");
  std::vector<uint32> commands = app_.commands();
  EXPECT_NE(std::ranges::find(commands, (uint32)msg_close_addon),
            commands.end());
}

TEST_F(AddOnWindowTest, AddsFilesOfSeveralFoldersBelowTheirCommonFolder) {
  // What is tested: QuickCreate for a/three.txt and b/four.txt, files of two
  // different folders. Success criteria: The archive is suggested in their
  // common folder (source/Archive.zip) and
  //   holds a/three.txt and b/four.txt with their folders.
  // Why it matters: Files from several folders must keep their relative paths;
  // stored flat,
  //   extracting would not restore their layout and equal names would collide.
  open({temp_.child("source/a/three.txt"), temp_.child("source/b/four.txt")});
  EXPECT_EQ(file_name(), temp_.child("source/Archive.zip"));

  create();
  const std::string listing =
      shell("unzip -Z1 '" + temp_.child("source/Archive.zip") + "'");
  EXPECT_NE(listing.find("a/three.txt"), std::string::npos) << listing;
  EXPECT_NE(listing.find("b/four.txt"), std::string::npos) << listing;
}

TEST_F(AddOnWindowTest, NamesTheArchiveOfOneFileAfterItAndItsType) {
  // What is tested: QuickCreate for one file, then choosing tar as the archive
  // type. Success criteria: The name suggested first is one.txt.zip; after
  // selecting tar it becomes
  //   one.txt.tar.
  // Why it matters: The name must follow the chosen type, or the archive's
  // extension would lie
  //   about its format and the system would open it with the wrong program.
  open({temp_.child("source/one.txt")});
  EXPECT_EQ(file_name(), temp_.child("source/one.txt.zip"));

  // another type replaces the extension
  (void)window_.find("AddOnWindow:ArkTypeField")
      .with<widgets::MenuField>([](widgets::MenuField& field) {
        widgets::MenuItem* tar = field.menu()->find_item("tar");
        if (tar == nullptr) {
          return false;
        }
        tar->set_marked(true);
        return true;
      });
  Message tar(msg_ark_type_selected);
  (void)tar.add_string(text_field, ".tar");
  ASSERT_TRUE(messenger_.send_message(tar).has_value());
  ASSERT_TRUE(wait_for([this]() {
    return file_name() == temp_.child("source/one.txt.tar");
  })) << file_name();
}

TEST_F(AddOnWindowTest, TellsOfAMissingFolderAndAnArchiveToBeOverwritten) {
  // What is tested: QuickCreate's status and Create button for a name in a
  // missing folder and for
  //   the name of an existing file.
  // Success criteria: A missing folder shows S_TA_DIR_MISSING and disables
  // Create; an existing
  //   file shows S_TA_OVERWRITE with Create enabled; creating then replaces
  //   old.zip by an archive of one.txt only.
  // Why it matters: The user must see beforehand that a file will be
  // overwritten and must not be
  //   able to start an archive that cannot be written; the new archive must
  //   take the old file's place.
  open({temp_.child("source/one.txt")});
  ASSERT_TRUE(window_.find("AddOnWindow:CreateBtn").is_enabled());

  set_file_name(temp_.child("missing/one.zip"));
  EXPECT_EQ(status(), str(s_ta_dir_missing));
  EXPECT_FALSE(window_.find("AddOnWindow:CreateBtn").is_enabled());

  std::ofstream(temp_.child("source/old.zip")) << "old";
  set_file_name(temp_.child("source/old.zip"));
  EXPECT_EQ(status(), str(s_ta_overwrite));
  EXPECT_TRUE(window_.find("AddOnWindow:CreateBtn").is_enabled());

  // the old file goes, the archive takes its place
  create();
  EXPECT_EQ(shell("unzip -Z1 '" + temp_.child("source/old.zip") + "'"),
            "one.txt\n");
}

TEST_F(AddOnWindowTest, WaitsForDroppedFiles) {
  // What is tested: QuickCreate opened without files, then a file dropped on it
  // as from the file
  //   manager (kDropBegin, kDropPosition, kDropFile, kDropComplete).
  // Success criteria: Without files the status is S_TA_NOT_READY, Create is
  // disabled and the
  //   window matches the snapshot "AddOnWindowWaiting"; after the drop the name
  //   is two.txt.zip and the status "ready", and Create makes an archive of
  //   two.txt.
  // Why it matters: Started without files, the window is only useful as a drop
  // target; NewGUI
  //   delivers drops from other programs as these messages, and a lost drop
  //   would leave the window useless.
  open({});
  EXPECT_EQ(status(), str(s_ta_not_ready));
  EXPECT_FALSE(window_.find("AddOnWindow:CreateBtn").is_enabled());
  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(window_, "AddOnWindowWaiting",
                                details::window_snapshot());

  // files from the file manager, dropped on the window
  auto event = [&](uint32 what, const char* path = nullptr) {
    Message message(what);
    (void)message.add_point("where", gfx::Point{100, 40});
    if (path != nullptr) {
      (void)message.add_string("path", path);
    }
    ASSERT_TRUE(messenger_.send_message(message).has_value());
  };
  event(msg_drop_begin);
  event(msg_drop_position);
  event(msg_drop_file, temp_.child("source/two.txt").c_str());
  event(msg_drop_complete);
  ASSERT_TRUE(wait_for([this]() {
    return file_name() == temp_.child("source/two.txt.zip");
  })) << file_name();
  EXPECT_EQ(status(), str(s_ta_ready));

  create();
  EXPECT_EQ(shell("unzip -Z1 '" + temp_.child("source/two.txt.zip") + "'"),
            "two.txt\n");
}

TEST(BeezerAppArgumentsTest, CreateOpensQuickCreateAndQuitsWithIt) {
  // What is tested: Beezer's application started as "beezer --create one.txt",
  // with its settings
  //   in a temporary XDG_CONFIG_HOME.
  // Success criteria: The QuickCreate window opens and no startup window;
  // clicking Create closes
  //   it, one.txt.zip exists, and the application quits (its messenger becomes
  //   invalid).
  // Why it matters: "--create" is the Linux stand-in for Haiku's Tracker
  // add-on; showing the
  //   startup window or creating nothing would break the one-step archive it
  //   promises.
  if (!has_zip()) {
    GTEST_SKIP() << "zip and unzip are missing";
  }

  const details::TempDirectory temp;
  ASSERT_EQ(create_directory(temp.child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.child("config").c_str(), 1);
  std::ofstream(temp.child("one.txt")) << "one\n";
  details::set_up_new_gui();
  {
    // "beezer --create one.txt"
    std::string program = "beezer";
    std::string create = "--create";
    std::string file = temp.child("one.txt");
    auto argv =
        std::to_array<char*>({program.data(), create.data(), file.data()});
    Beezer app(3, argv.data());
    (void)prefs_misc().set_string(pf_default_ark, "zip");
    Driver driver(app);
    (void)driver.wait_for_idle();

    const WindowRef window = driver.window(str(s_ta_title));
    ASSERT_TRUE(window.is_valid());
    EXPECT_FALSE(driver.window(app_title).is_valid()) << "no startup window";

    // closing it quits the application
    ASSERT_TRUE(driver.click(window.find("AddOnWindow:CreateBtn")).has_value());
    EXPECT_TRUE(details::wait_until_closed(window));
    bool quit = false;
    for (int i = 0; i < 500 && !quit; i++) {
      quit = !app_messenger().is_valid();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_TRUE(quit) << "the application quits with its only window";
    EXPECT_TRUE(BEntry(temp.child("one.txt.zip").c_str()).Exists());
  }
  unsetenv("XDG_CONFIG_HOME");
}

TEST(BeezerAppArgumentsTest, OpensEveryArchiveNamed) {
  // What is tested: Beezer's application started with two zip archives as
  // arguments. Success criteria: Two main windows open, titled first.zip and
  // second.zip, and no startup
  //   window; quitting the application closes both.
  // Why it matters: Archives opened from a file manager or a shell arrive as
  // arguments; the first
  //   one must not be mistaken for the program's name and skipped, and none may
  //   be lost.
  if (!has_zip()) {
    GTEST_SKIP() << "zip and unzip are missing";
  }

  const details::TempDirectory temp;
  ASSERT_EQ(create_directory(temp.child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.child("config").c_str(), 1);
  std::ofstream(temp.child("one.txt")) << "one\n";
  shell("cd '" + temp.path() +
        "' && zip -q first.zip one.txt && zip -q second.zip one.txt");
  details::set_up_new_gui();
  {
    std::string program = "beezer";
    std::string first = temp.child("first.zip");
    std::string second = temp.child("second.zip");
    auto argv =
        std::to_array<char*>({program.data(), first.data(), second.data()});
    Beezer app(3, argv.data());
    Driver driver(app);
    (void)driver.wait_for_idle();
    EXPECT_EQ(app.count_main_windows(), 2)
        << "the first argument is an archive, not the program";

    const WindowRef first_window = driver.window("first.zip");
    const WindowRef second_window = driver.window("second.zip");
    EXPECT_FALSE(driver.window(app_title).is_valid()) << "no startup window";
    ASSERT_TRUE(app_messenger().send_message(msg_quit_requested).has_value());
    EXPECT_TRUE(details::wait_until_closed(first_window));
    EXPECT_TRUE(details::wait_until_closed(second_window));
  }
  unsetenv("XDG_CONFIG_HOME");
}

}  // namespace

}  // namespace beezer_app
