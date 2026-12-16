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
#include <Errors.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/text_field.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's setenv(), unsetenv()

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using details::RecordingApp;
using details::UiEnvironment;

std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

class SplitJoinTest : public testing::Test {
 protected:
  void SetUp() override {
    for (int i = 0; i < 1000; i++) {
      content_ += static_cast<char>('a' + ((i * 7) % 26));
    }
    std::ofstream(temp_.child("data.bin"), std::ios::binary) << content_;
    ASSERT_EQ(create_directory(temp_.child("pieces").c_str(), 0755), B_OK);
    ASSERT_EQ(create_directory(temp_.child("joined").c_str(), 0755), B_OK);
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

  static void set_text(WindowRef& window, const char* name,
                       const std::string& text) {
    (void)window.find(name).with<widgets::TextField>(
        [&text](widgets::TextField& control) {
          control.set_text(text);
          return true;
        });
  }

  static void uncheck(WindowRef& window, const char* name) {
    (void)window.find(name).with<widgets::CheckBox>([](widgets::CheckBox& box) {
      box.set_value(widgets::control_off);
      return true;
    });
  }

  // Presses the button \a label of the alert titled \a title once it shows.
  bool answer(const char* title, const char* label) {
    WindowRef alert;
    if (!wait_for([&]() {
          alert = driver_.window(title);
          return alert.is_valid();
        })) {
      return false;
    }
    return driver_.click(alert.find_by_label(label)).has_value();
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
  details::TempDirectory temp_;
  RecentMgr files_{5, nullptr, rit_file, true};
  RecentMgr dirs_{5, nullptr, rit_folder, true};
  std::string content_;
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
  auto splitter = std::make_unique<FileSplitterWindow>(&files_, &dirs_);
  splitter->show();
  const Messenger split_messenger = *Looper::run(std::move(splitter));
  WindowRef split = driver_.window(str(s_file_splitter_title));
  ASSERT_TRUE(split.is_valid());
  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(split, "FileSplitterWindow",
                                details::window_snapshot());

  Message file(msg_tools_file_splitter);
  (void)file.add_string("paths", temp_.child("data.bin"));
  ASSERT_TRUE(split_messenger.send_message(file).has_value());
  set_text(split, "FileSplitterView:FolderPathView", temp_.child("pieces"));
  (void)split.find("FileSplitterWindow:PrefixView")
      .with<widgets::MenuField>([](widgets::MenuField& field) {
        field.menu()->item_at(0)->set_marked(true);  // bytes
        return true;
      });
  set_text(split, "FileSplitterWindow:CustomSizeView", "300");
  uncheck(split, "FileSplitterWindow:OpenDirChk");
  (void)split.find("FileSplitterWindow:CreateChk")
      .with<widgets::CheckBox>([](widgets::CheckBox& box) {
        box.set_value(widgets::control_on);
        return true;
      });
  ASSERT_TRUE(split_messenger.send_message(FileSplitterWindow::msg_update_data)
                  .has_value());
  ASSERT_TRUE(wait_for([&]() {
    return split.find("FileSplitterWindow:SizeStr").text() != "-";
  }));
  ASSERT_TRUE(
      driver_.click(split.find("FileSplitterWindow:SplitBtn")).has_value());
  ASSERT_TRUE(answer("Done", str(s_ok)));
  EXPECT_TRUE(details::wait_until_closed(split)) << "it closes after splitting";

  for (const char* piece :
       {"data.bin_01", "data.bin_02", "data.bin_03", "data.bin_04"}) {
    EXPECT_TRUE(
        BEntry(temp_.child(std::string("pieces/") + piece).c_str()).Exists())
        << piece;
  }
  EXPECT_EQ(std::filesystem::file_size(temp_.child("pieces/data.bin_04")),
            100U);

  // the script joins them
  const std::string script = temp_.child("pieces/_Create_data.bin");
  ASSERT_TRUE(BEntry(script.c_str()).Exists());
  EXPECT_EQ(system(("'" + script + "'").c_str()), 0);
  EXPECT_EQ(read_file(temp_.child("pieces/data.bin")), content_);
  std::filesystem::remove(temp_.child("pieces/data.bin"));

  // Join: the first piece, into another folder
  auto joiner = std::make_unique<FileJoinerWindow>(&dirs_);
  joiner->show();
  const Messenger join_messenger = *Looper::run(std::move(joiner));
  WindowRef join = driver_.window(str(s_file_joiner_title));
  ASSERT_TRUE(join.is_valid());
  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(join, "FileJoinerWindow",
                                details::window_snapshot());
  Message first(FileJoinerWindow::msg_join_file_selected);
  (void)first.add_string("paths", temp_.child("pieces/data.bin_01"));
  ASSERT_TRUE(join_messenger.send_message(first).has_value());
  ASSERT_TRUE(wait_for(
      [&]() { return join.find("FileJoinerWindow:SizeStr").text() != "-"; }));
  set_text(join, "FileJoinerWindow:FolderPathView", temp_.child("joined"));
  uncheck(join, "FileJoinerwindow:OpenChk");
  ASSERT_TRUE(join_messenger.send_message(FileJoinerWindow::msg_update_data)
                  .has_value());
  ASSERT_TRUE(driver_.click(join.find("FileJoinerWindow:JoinBtn")).has_value());
  ASSERT_TRUE(answer("Done", str(s_ok)));
  EXPECT_TRUE(details::wait_until_closed(join));
  EXPECT_EQ(read_file(temp_.child("joined/data.bin")), content_);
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
  std::ofstream(temp_.child("pieces/" + name), std::ios::binary) << content_;

  auto splitter = std::make_unique<FileSplitterWindow>(&files_, &dirs_);
  splitter->show();
  const Messenger split_messenger = *Looper::run(std::move(splitter));
  WindowRef split = driver_.window(str(s_file_splitter_title));
  ASSERT_TRUE(split.is_valid());
  Message file(msg_tools_file_splitter);
  (void)file.add_string("paths", temp_.child("pieces/" + name));
  ASSERT_TRUE(split_messenger.send_message(file).has_value());
  (void)split.find("FileSplitterWindow:PrefixView")
      .with<widgets::MenuField>([](widgets::MenuField& field) {
        field.menu()->item_at(0)->set_marked(true);  // bytes
        return true;
      });
  set_text(split, "FileSplitterWindow:CustomSizeView", "300");
  uncheck(split, "FileSplitterWindow:OpenDirChk");
  (void)split.find("FileSplitterWindow:CreateChk")
      .with<widgets::CheckBox>([](widgets::CheckBox& box) {
        box.set_value(widgets::control_on);
        return true;
      });
  ASSERT_TRUE(split_messenger.send_message(FileSplitterWindow::msg_update_data)
                  .has_value());
  ASSERT_TRUE(wait_for([&]() {
    return split.find("FileSplitterWindow:SizeStr").text() != "-";
  }));
  ASSERT_TRUE(
      driver_.click(split.find("FileSplitterWindow:SplitBtn")).has_value());
  ASSERT_TRUE(answer("Done", str(s_ok)));
  EXPECT_TRUE(details::wait_until_closed(split));

  std::filesystem::remove(temp_.child("pieces/" + name));
  const std::string script = temp_.child("pieces/_Create_" + name);
  ASSERT_TRUE(BEntry(script.c_str()).Exists());
  // run from another folder, as a user would start it
  setenv("BEEZER_TEST_SCRIPT", script.c_str(), 1);
  EXPECT_EQ(
      system(("cd '" + temp_.path() + "' && \"$BEEZER_TEST_SCRIPT\"").c_str()),
      0);
  unsetenv("BEEZER_TEST_SCRIPT");
  EXPECT_FALSE(BEntry(temp_.child("pieces/pwned").c_str()).Exists())
      << "no command from the name";
  EXPECT_FALSE(BEntry(temp_.child("pwned").c_str()).Exists())
      << "no command from the name";
  EXPECT_EQ(read_file(temp_.child("pieces/" + name)), content_);
}

}  // namespace

}  // namespace beezer_app
