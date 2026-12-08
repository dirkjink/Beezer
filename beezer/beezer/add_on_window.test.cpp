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
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;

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

bool HasZip() {
  return Shell("command -v zip && command -v unzip").find("unzip") !=
         std::string::npos;
}

class AddOnWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    if (!HasZip()) {
      GTEST_SKIP() << "zip and unzip are missing";
    }

    for (Preferences* prefs :
         {&_prefs_state, &_prefs_windows, &_prefs_extract, &_prefs_add,
          &_prefs_paths, &_prefs_misc, &_prefs_interface}) {
      prefs->MakeEmpty();
    }
    (void)_prefs_misc.SetString(kPfDefaultArk, "zip");
    ASSERT_EQ(create_directory(fTemp.Child("settings").c_str(), 0755), B_OK);
    SetSettingsDirectory(fTemp.Child("settings").c_str());

    ASSERT_EQ(create_directory(fTemp.Child("source/a").c_str(), 0755), B_OK);
    ASSERT_EQ(create_directory(fTemp.Child("source/b").c_str(), 0755), B_OK);
    std::ofstream(fTemp.Child("source/one.txt")) << "one\n";
    std::ofstream(fTemp.Child("source/two.txt")) << "two\n";
    std::ofstream(fTemp.Child("source/a/three.txt")) << "three\n";
    std::ofstream(fTemp.Child("source/b/four.txt")) << "four\n";
  }

  void TearDown() override {
    if (fWindow.IsValid()) {
      (void)fMessenger.SendMessage(kQuitRequested);
      (void)beezer_test::WaitUntilClosed(fWindow);
    }
    SetSettingsDirectory(NULL);
  }

  void Open(const std::vector<std::string>& paths) {
    auto window = std::make_unique<AddOnWindow>(paths);
    window->Show();
    fMessenger = *BLooper::Run(std::move(window));
    fWindow = fDriver.Window(str(S_TA_TITLE));
    ASSERT_TRUE(fWindow.IsValid());
  }

  bool WaitFor(const std::function<bool()>& condition) {
    for (int i = 0; i < 1000; i++) {
      (void)fDriver.WaitForIdle();
      if (condition()) {
        return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
  }

  std::string FileName() {
    std::string name;
    (void)fWindow.Find("AddOnWindow:fileName")
        .With<BTextControl>([&name](BTextControl& control) {
          name = std::string(control.Text());
          return true;
        });
    return name;
  }

  void SetFileName(const std::string& name) {
    (void)fWindow.Find("AddOnWindow:fileName")
        .With<BTextControl>([&name](BTextControl& control) {
          control.SetText(name);
          return true;
        });
    ASSERT_TRUE(fMessenger.SendMessage(M_FILENAME_CHANGED).has_value());
    (void)fDriver.WaitForIdle();
  }

  std::string Status() {
    std::string text;
    (void)fWindow.Find("AddOnWindow:StatusStr")
        .With<BeezerStringView>([&text](BeezerStringView& view) {
          text = view.Text();
          return true;
        });
    return text;
  }

  // Creates the archive and waits until the window is gone.
  void Create() {
    ASSERT_TRUE(
        fDriver.Click(fWindow.Find("AddOnWindow:CreateBtn")).has_value());
    ASSERT_TRUE(beezer_test::WaitUntilClosed(fWindow)) << Status();
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  Driver fDriver{fApp};
  TempDirectory fTemp;
  BMessenger fMessenger;
  WindowRef fWindow;
};

TEST_F(AddOnWindowTest, CreatesAnArchiveOfTheFilesInTheirFolder) {
  // What is tested: The QuickCreate window (AddOnWindow) for two files of one
  // folder, with zip as
  //   the default type, creating the archive with its Create button.
  // Success criteria: The suggested name is <folder>/Archive.zip and the status
  // "ready"; the
  //   window matches the snapshot "AddOnWindow" (with the name "/Archive.zip");
  //   after Create the window closes, the archive holds exactly one.txt and
  //   two.txt with their content, and the application gets M_CLOSE_ADDON.
  // Why it matters: QuickCreate replaces Haiku's Tracker add-on ("beezer
  // --create"); a wrong
  //   name, folder or content would put an unexpected archive next to the
  //   user's files.
  Open({fTemp.Child("source/one.txt"), fTemp.Child("source/two.txt")});
  EXPECT_EQ(FileName(), fTemp.Child("source/Archive.zip"));
  EXPECT_EQ(Status(), str(S_TA_READY));

  // the window, with a name that is the same everywhere
  SetFileName("/Archive.zip");
  EXPECT_IMAGE_SNAPSHOT(fWindow, "AddOnWindow", beezer_test::WindowSnapshot());
  SetFileName(fTemp.Child("source/Archive.zip"));

  Create();
  const std::string listing =
      Shell("unzip -Z1 '" + fTemp.Child("source/Archive.zip") + "'");
  EXPECT_EQ(listing, "one.txt\ntwo.txt\n");
  EXPECT_EQ(
      Shell("unzip -p '" + fTemp.Child("source/Archive.zip") + "' two.txt"),
      "two\n");
  std::vector<uint32> commands = fApp.Commands();
  EXPECT_NE(std::find(commands.begin(), commands.end(), (uint32)M_CLOSE_ADDON),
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
  Open({fTemp.Child("source/a/three.txt"), fTemp.Child("source/b/four.txt")});
  EXPECT_EQ(FileName(), fTemp.Child("source/Archive.zip"));

  Create();
  const std::string listing =
      Shell("unzip -Z1 '" + fTemp.Child("source/Archive.zip") + "'");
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
  Open({fTemp.Child("source/one.txt")});
  EXPECT_EQ(FileName(), fTemp.Child("source/one.txt.zip"));

  // another type replaces the extension
  (void)fWindow.Find("AddOnWindow:ArkTypeField")
      .With<BMenuField>([](BMenuField& field) {
        BMenuItem* tar = field.Menu()->FindItem("tar");
        if (tar == nullptr) {
          return false;
        }
        tar->SetMarked(true);
        return true;
      });
  BMessage tar(M_ARK_TYPE_SELECTED);
  (void)tar.AddString(kText, ".tar");
  ASSERT_TRUE(fMessenger.SendMessage(tar).has_value());
  ASSERT_TRUE(WaitFor([this]() {
    return FileName() == fTemp.Child("source/one.txt.tar");
  })) << FileName();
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
  Open({fTemp.Child("source/one.txt")});
  ASSERT_TRUE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());

  SetFileName(fTemp.Child("missing/one.zip"));
  EXPECT_EQ(Status(), str(S_TA_DIR_MISSING));
  EXPECT_FALSE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());

  std::ofstream(fTemp.Child("source/old.zip")) << "old";
  SetFileName(fTemp.Child("source/old.zip"));
  EXPECT_EQ(Status(), str(S_TA_OVERWRITE));
  EXPECT_TRUE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());

  // the old file goes, the archive takes its place
  Create();
  EXPECT_EQ(Shell("unzip -Z1 '" + fTemp.Child("source/old.zip") + "'"),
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
  Open({});
  EXPECT_EQ(Status(), str(S_TA_NOT_READY));
  EXPECT_FALSE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());
  EXPECT_IMAGE_SNAPSHOT(fWindow, "AddOnWindowWaiting",
                        beezer_test::WindowSnapshot());

  // files from the file manager, dropped on the window
  auto event = [&](uint32 what, const char* path = nullptr) {
    BMessage message(what);
    (void)message.AddPoint("where", gfx::Point{100, 40});
    if (path != nullptr) {
      (void)message.AddString("path", path);
    }
    ASSERT_TRUE(fMessenger.SendMessage(message).has_value());
  };
  event(kDropBegin);
  event(kDropPosition);
  event(kDropFile, fTemp.Child("source/two.txt").c_str());
  event(kDropComplete);
  ASSERT_TRUE(WaitFor([this]() {
    return FileName() == fTemp.Child("source/two.txt.zip");
  })) << FileName();
  EXPECT_EQ(Status(), str(S_TA_READY));

  Create();
  EXPECT_EQ(Shell("unzip -Z1 '" + fTemp.Child("source/two.txt.zip") + "'"),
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
  if (!HasZip()) {
    GTEST_SKIP() << "zip and unzip are missing";
  }

  TempDirectory temp;
  ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
  std::ofstream(temp.Child("one.txt")) << "one\n";
  beezer_test::SetUpNewGui();
  {
    // "beezer --create one.txt"
    std::string program = "beezer", create = "--create",
                file = temp.Child("one.txt");
    char* argv[] = {program.data(), create.data(), file.data()};
    Beezer app(3, argv);
    (void)_prefs_misc.SetString(kPfDefaultArk, "zip");
    Driver driver(app);
    (void)driver.WaitForIdle();

    WindowRef window = driver.Window(str(S_TA_TITLE));
    ASSERT_TRUE(window.IsValid());
    EXPECT_FALSE(driver.Window(K_APP_TITLE).IsValid()) << "no startup window";

    // closing it quits the application
    ASSERT_TRUE(driver.Click(window.Find("AddOnWindow:CreateBtn")).has_value());
    EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
    bool quit = false;
    for (int i = 0; i < 500 && !quit; i++) {
      quit = !AppMessenger().IsValid();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_TRUE(quit) << "the application quits with its only window";
    EXPECT_TRUE(BEntry(temp.Child("one.txt.zip").c_str()).Exists());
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
  if (!HasZip()) {
    GTEST_SKIP() << "zip and unzip are missing";
  }

  TempDirectory temp;
  ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
  setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
  std::ofstream(temp.Child("one.txt")) << "one\n";
  Shell("cd '" + temp.Path() +
        "' && zip -q first.zip one.txt && zip -q second.zip one.txt");
  beezer_test::SetUpNewGui();
  {
    std::string program = "beezer", first = temp.Child("first.zip"),
                second = temp.Child("second.zip");
    char* argv[] = {program.data(), first.data(), second.data()};
    Beezer app(3, argv);
    Driver driver(app);
    (void)driver.WaitForIdle();
    EXPECT_EQ(app.CountMainWindows(), 2)
        << "the first argument is an archive, not the program";

    WindowRef firstWindow = driver.Window("first.zip");
    WindowRef secondWindow = driver.Window("second.zip");
    EXPECT_FALSE(driver.Window(K_APP_TITLE).IsValid()) << "no startup window";
    ASSERT_TRUE(AppMessenger().SendMessage(kQuitRequested).has_value());
    EXPECT_TRUE(beezer_test::WaitUntilClosed(firstWindow));
    EXPECT_TRUE(beezer_test::WaitUntilClosed(secondWindow));
  }
  unsetenv("XDG_CONFIG_HOME");
}

}  // namespace
