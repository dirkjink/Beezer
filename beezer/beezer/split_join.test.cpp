/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The file splitter and joiner: a file split into pieces of 300 bytes with the
// script that joins them, and joined again by the joiner into another folder.

#include <beezer/file_joiner/file_joiner_window.hpp>
#include <beezer/file_splitter/file_splitter_window.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/private/ui_test.hpp>
#include <beezer/recent_mgr.hpp>

#include <Directory.h>
#include <Entry.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <thread>

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;

std::string ReadFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
}

class SplitJoinTest : public testing::Test {
 protected:
  void SetUp() override {
    for (int i = 0; i < 1000; i++) {
      fContent += static_cast<char>('a' + (i * 7) % 26);
    }
    std::ofstream(fTemp.Child("data.bin"), std::ios::binary) << fContent;
    ASSERT_EQ(create_directory(fTemp.Child("pieces").c_str(), 0755), B_OK);
    ASSERT_EQ(create_directory(fTemp.Child("joined").c_str(), 0755), B_OK);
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

  void SetText(WindowRef& window, const char* name, const std::string& text) {
    (void)window.Find(name).With<BTextControl>([&text](BTextControl& control) {
      control.SetText(text);
      return true;
    });
  }

  void Uncheck(WindowRef& window, const char* name) {
    (void)window.Find(name).With<BCheckBox>([](BCheckBox& box) {
      box.SetValue(kControlOff);
      return true;
    });
  }

  // Presses the button \a label of the alert titled \a title once it shows.
  bool Answer(const char* title, const char* label) {
    WindowRef alert;
    if (!WaitFor([&]() {
          alert = fDriver.Window(title);
          return alert.IsValid();
        })) {
      return false;
    }
    return fDriver.Click(alert.FindByLabel(label)).has_value();
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  Driver fDriver{fApp};
  TempDirectory fTemp;
  RecentMgr fFiles{5, nullptr, ritFile, true};
  RecentMgr fDirs{5, nullptr, ritFolder, true};
  std::string fContent;
};

TEST_F(SplitJoinTest, SplitsWithAScriptAndJoinsElsewhere) {
  // What is tested: The file splitter cutting a 1000-byte file into pieces of
  // 300 bytes with the
  //   joining script, the script run, then the file joiner joining from the
  //   first piece into another folder.
  // Success criteria: Both windows match their snapshots; there are four
  // pieces, the last of 100
  //   bytes; the script exists, exits with 0 and rebuilds the file exactly; the
  //   joiner writes joined/data.bin equal to the original; both windows close
  //   after their "Done" alert.
  // Why it matters: Split files are moved in pieces and joined elsewhere, with
  // Beezer or with the
  //   script alone; a lost byte or a wrong piece would corrupt the joined file.

  // Split: the file, the folder for the pieces, 300 bytes each, with the
  // joining script
  auto splitter = std::make_unique<FileSplitterWindow>(&fFiles, &fDirs);
  splitter->Show();
  BMessenger splitMessenger = *BLooper::Run(std::move(splitter));
  WindowRef split = fDriver.Window(str(S_FILE_SPLITTER_TITLE));
  ASSERT_TRUE(split.IsValid());
  EXPECT_IMAGE_SNAPSHOT(split, "FileSplitterWindow",
                        beezer_test::WindowSnapshot());

  BMessage file(M_TOOLS_FILE_SPLITTER);
  (void)file.AddString("paths", fTemp.Child("data.bin"));
  ASSERT_TRUE(splitMessenger.SendMessage(file).has_value());
  SetText(split, "FileSplitterView:FolderPathView", fTemp.Child("pieces"));
  (void)split.Find("FileSplitterWindow:PrefixView")
      .With<BMenuField>([](BMenuField& field) {
        field.Menu()->ItemAt(0)->SetMarked(true);  // bytes
        return true;
      });
  SetText(split, "FileSplitterWindow:CustomSizeView", "300");
  Uncheck(split, "FileSplitterWindow:OpenDirChk");
  (void)split.Find("FileSplitterWindow:CreateChk")
      .With<BCheckBox>([](BCheckBox& box) {
        box.SetValue(kControlOn);
        return true;
      });
  ASSERT_TRUE(splitMessenger.SendMessage(M_UPDATE_DATA).has_value());
  ASSERT_TRUE(WaitFor([&]() {
    return split.Find("FileSplitterWindow:SizeStr").Text() != "-";
  }));
  ASSERT_TRUE(
      fDriver.Click(split.Find("FileSplitterWindow:SplitBtn")).has_value());
  ASSERT_TRUE(Answer("Done", str(S_OK)));
  EXPECT_TRUE(beezer_test::WaitUntilClosed(split))
      << "it closes after splitting";

  for (const char* piece :
       {"data.bin_01", "data.bin_02", "data.bin_03", "data.bin_04"}) {
    EXPECT_TRUE(
        BEntry(fTemp.Child(std::string("pieces/") + piece).c_str()).Exists())
        << piece;
  }
  EXPECT_EQ(std::filesystem::file_size(fTemp.Child("pieces/data.bin_04")),
            100u);

  // the script joins them
  std::string script = fTemp.Child("pieces/_Create_data.bin");
  ASSERT_TRUE(BEntry(script.c_str()).Exists());
  EXPECT_EQ(system(("'" + script + "'").c_str()), 0);
  EXPECT_EQ(ReadFile(fTemp.Child("pieces/data.bin")), fContent);
  std::filesystem::remove(fTemp.Child("pieces/data.bin"));

  // Join: the first piece, into another folder
  auto joiner = std::make_unique<FileJoinerWindow>(&fDirs);
  joiner->Show();
  BMessenger joinMessenger = *BLooper::Run(std::move(joiner));
  WindowRef join = fDriver.Window(str(S_FILE_JOINER_TITLE));
  ASSERT_TRUE(join.IsValid());
  EXPECT_IMAGE_SNAPSHOT(join, "FileJoinerWindow",
                        beezer_test::WindowSnapshot());
  BMessage first(M_JOIN_FILE_SELECTED);
  (void)first.AddString("paths", fTemp.Child("pieces/data.bin_01"));
  ASSERT_TRUE(joinMessenger.SendMessage(first).has_value());
  ASSERT_TRUE(WaitFor(
      [&]() { return join.Find("FileJoinerWindow:SizeStr").Text() != "-"; }));
  SetText(join, "FileJoinerWindow:FolderPathView", fTemp.Child("joined"));
  Uncheck(join, "FileJoinerwindow:OpenChk");
  ASSERT_TRUE(joinMessenger.SendMessage(M_UPDATE_DATA).has_value());
  ASSERT_TRUE(fDriver.Click(join.Find("FileJoinerWindow:JoinBtn")).has_value());
  ASSERT_TRUE(Answer("Done", str(S_OK)));
  EXPECT_TRUE(beezer_test::WaitUntilClosed(join));
  EXPECT_EQ(ReadFile(fTemp.Child("joined/data.bin")), fContent);
}

// The joining script names the pieces in quotes only: shell syntax in a name
// runs nothing, and a name with a leading '-' is no option of cat
TEST_F(SplitJoinTest, ScriptTakesHostileNamesAsNames) {
  // What is tested: The joining script for a file named "-x $(touch pwned)
  // `touch pwned` 'q\" ;
  //   touch pwned", run from another folder.
  // Success criteria: The script exists and exits with 0, no file "pwned"
  // appears in either
  //   folder, and the file is rebuilt exactly.
  // Why it matters: Users run the script, often on other machines; shell syntax
  // in a file name
  //   must not run commands, and a leading '-' must not become an option of
  //   cat.
  const std::string name = "-x $(touch pwned) `touch pwned` 'q\" ; touch pwned";
  std::ofstream(fTemp.Child("pieces/" + name), std::ios::binary) << fContent;

  auto splitter = std::make_unique<FileSplitterWindow>(&fFiles, &fDirs);
  splitter->Show();
  BMessenger splitMessenger = *BLooper::Run(std::move(splitter));
  WindowRef split = fDriver.Window(str(S_FILE_SPLITTER_TITLE));
  ASSERT_TRUE(split.IsValid());
  BMessage file(M_TOOLS_FILE_SPLITTER);
  (void)file.AddString("paths", fTemp.Child("pieces/" + name));
  ASSERT_TRUE(splitMessenger.SendMessage(file).has_value());
  (void)split.Find("FileSplitterWindow:PrefixView")
      .With<BMenuField>([](BMenuField& field) {
        field.Menu()->ItemAt(0)->SetMarked(true);  // bytes
        return true;
      });
  SetText(split, "FileSplitterWindow:CustomSizeView", "300");
  Uncheck(split, "FileSplitterWindow:OpenDirChk");
  (void)split.Find("FileSplitterWindow:CreateChk")
      .With<BCheckBox>([](BCheckBox& box) {
        box.SetValue(kControlOn);
        return true;
      });
  ASSERT_TRUE(splitMessenger.SendMessage(M_UPDATE_DATA).has_value());
  ASSERT_TRUE(WaitFor([&]() {
    return split.Find("FileSplitterWindow:SizeStr").Text() != "-";
  }));
  ASSERT_TRUE(
      fDriver.Click(split.Find("FileSplitterWindow:SplitBtn")).has_value());
  ASSERT_TRUE(Answer("Done", str(S_OK)));
  EXPECT_TRUE(beezer_test::WaitUntilClosed(split));

  std::filesystem::remove(fTemp.Child("pieces/" + name));
  std::string script = fTemp.Child("pieces/_Create_" + name);
  ASSERT_TRUE(BEntry(script.c_str()).Exists());
  // run from another folder, as a user would start it
  setenv("BEEZER_TEST_SCRIPT", script.c_str(), 1);
  EXPECT_EQ(
      system(("cd '" + fTemp.Path() + "' && \"$BEEZER_TEST_SCRIPT\"").c_str()),
      0);
  unsetenv("BEEZER_TEST_SCRIPT");
  EXPECT_FALSE(BEntry(fTemp.Child("pieces/pwned").c_str()).Exists())
      << "no command from the name";
  EXPECT_FALSE(BEntry(fTemp.Child("pwned").c_str()).Exists())
      << "no command from the name";
  EXPECT_EQ(ReadFile(fTemp.Child("pieces/" + name)), fContent);
}

}  // namespace
