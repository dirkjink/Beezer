/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The window of an archive with a real zip archive (zip and unzip): it opens
// and lists the archive, extracts all or the selection, tests it, deletes from
// it and adds to it, asking what it asks in alerts; entries are dragged out as
// files and files dropped on it are added; the bars and the log are toggled.

#include <beezer/main_window.hpp>

#include <beezer/RegExString/RegExString.hpp>
#include <beezer/app_constants.hpp>
#include <beezer/beezer_list_view.hpp>
#include <beezer/image_button.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/private/ui_test.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/rule_mgr.hpp>
#include <beezer/window_mgr.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/app_defs.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/platform/headless_platform.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/test/gtest.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <stdio.h>  // NOLINT(modernize-deprecated-headers): POSIX's pclose(), popen()
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's setenv()
#include <sys/time.h>
#include <time.h>  // NOLINT(modernize-deprecated-headers): POSIX's tzset()

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using details::RecordingApp;
using details::UiEnvironment;
using ngui::platform::HeadlessWindow;

void write_file(const std::string& path, const std::string& content) {
  std::ofstream out(path, std::ios::binary);
  out << content;
}

std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The output of a command run in \a directory
std::string shell(const std::string& directory, const std::string& command) {
  std::string output;
  const std::string line = "cd '" + directory + "' && " + command + " 2>&1";
  if (FILE* pipe = popen(line.c_str(), "r")) {
    std::array<char, 256> buffer{};
    while (fgets(buffer.data(), sizeof(buffer), pipe) != nullptr) {
      output += buffer.data();
    }
    pclose(pipe);
  }
  return output;
}

class MainWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    if (shell("/", "command -v zip && command -v unzip").find("unzip") ==
        std::string::npos) {
      GTEST_SKIP() << "zip and unzip are missing";
    }

    // the dates of the files are fixed and shown in UTC, so that the window
    // looks the same everywhere
    setenv("TZ", "UTC", 1);
    tzset();

    for (Preferences* prefs :
         {&prefs_state(), &prefs_windows(), &prefs_extract(), &prefs_add(),
          &prefs_paths(), &prefs_misc(), &prefs_interface()}) {
      prefs->make_empty();
    }
    // the tests open no file manager after extracting
    (void)prefs_extract().set_bool(pf_open, false);

    ASSERT_EQ(create_directory(temp_.child("settings").c_str(), 0755), B_OK);
    set_settings_directory(temp_.child("settings").c_str());
    BDirectory settings(temp_.child("settings").c_str());
    rules_ = std::make_unique<RuleMgr>(&settings, rule_file_name);

    ASSERT_EQ(create_directory(temp_.child("source/dir/sub").c_str(), 0755),
              B_OK);
    write_file(temp_.child("source/a.txt"), "alpha\n");
    write_file(temp_.child("source/dir/b.c"), "int b;\n");
    write_file(temp_.child("source/dir/sub/c.txt"), "gamma gamma gamma\n");
    // 2023-07-12 08:32 UTC
    // <sys/time.h> provides timeval, which glibc declares in an internal header
    // NOLINTBEGIN(misc-include-cleaner)
    const auto date =
        std::to_array<timeval>({{.tv_sec = 1689150720, .tv_usec = 0},
                                {.tv_sec = 1689150720, .tv_usec = 0}});
    // NOLINTEND(misc-include-cleaner)
    for (const char* path : {"a.txt", "dir/b.c", "dir/sub/c.txt"}) {
      ASSERT_EQ(utimes(temp_.child(std::string("source/") + path).c_str(),
                       date.data()),
                0);
    }
    archive_ = temp_.child("archive.zip");
    shell(temp_.child("source"),
          "TZ=UTC zip -qrX '" + archive_ + "' a.txt dir");
    ASSERT_TRUE(BEntry(archive_.c_str()).Exists());
  }

  void TearDown() override {
    if (window_.is_valid()) {
      (void)window_.send_message(msg_quit_requested);
      for (int i = 0; i < 500 && window_.is_valid(); i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
    }
    set_settings_directory(nullptr);
  }

  // Opens the archive in a window as the application does and waits until it is
  // listed.
  void open(const std::string& path) {
    auto window =
        std::make_unique<MainWindow>(gfx::Rect{0, 0, 711, 501}, &window_mgr_,
                                     &recent_, &extract_, rules_.get());
    window->load_default_settings();
    window->show();
    window_ = *Looper::run(std::move(window));
    window_mgr_.add_window(window_, str(s_untitled));
    Message open(msg_open_requested);
    (void)open.add_string(path_field, path);
    ASSERT_TRUE(window_.send_message(open).has_value());
  }

  void open_archive() {
    open(archive_);
    ASSERT_TRUE(
        wait_for([this]() { return listed_entries().size() == 5 && !busy(); }));
  }

  WindowRef main_window() {
    return driver_.window(std::filesystem::path(archive_).filename().string());
  }

  ViewRef list() { return main_window().find("MainWindow:ListView"); }

  // Waits until \a condition holds, with the windows idle.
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

  // The paths of the entries in the list
  std::vector<std::string> listed_entries() {
    return list()
        .with<BeezerListView>([](BeezerListView& list) {
          std::vector<std::string> paths;
          for (ListEntry* entry : list.all_entries()) {
            paths.emplace_back(entry->full_path.String());
          }
          return paths;
        })
        .value_or(std::vector<std::string>());
  }

  bool busy() {
    return list()
        .with<BeezerListView>([](BeezerListView& list) {
          auto* window = dynamic_cast<MainWindow*>(list.window());
          return window == nullptr || window->is_busy();
        })
        .value_or(true);
  }

  std::string log_text() {
    return main_window()
        .find("MainWindow:LogTextView")
        .with<widgets::TextView>(
            [](widgets::TextView& text) { return std::string(text.text()); })
        .value_or(std::string());
  }

  // How often \a text is in the log
  size_t in_log(const char* text) {
    const std::string log = log_text();
    size_t count = 0;
    for (size_t at = log.find(text); at != std::string::npos;
         at = log.find(text, at + 1)) {
      count++;
    }
    return count;
  }

  // The middle of the item at the end of \a path in the menu bar of \a
  // window, on the screen; an empty name is a menu's first item
  static gfx::Point menu_item_middle(WindowRef& window,
                                     const std::vector<std::string>& path) {
    gfx::Point middle{-1, -1};
    (void)window.find("MainMenu").run([&](View& view) {
      auto* menu = dynamic_cast<widgets::Menu*>(&view);
      for (size_t i = 0; i < path.size() && menu != nullptr; i++) {
        widgets::MenuItem* item =
            path[i].empty() ? menu->item_at(0) : menu->find_item(path[i]);
        if (item == nullptr) {
          return;
        }
        if (i + 1 == path.size()) {
          const gfx::Rect frame = item->frame();
          middle = menu->convert_to_screen(
              {(frame.x0 + frame.x1) / 2, (frame.y0 + frame.y1) / 2});
        }
        menu = item->submenu();
      }
    });
    return middle;
  }

  // The open popups (menus) of \a main
  std::vector<HeadlessWindow*> popups_of(HeadlessWindow* main) {
    std::vector<HeadlessWindow*> open;
    for (HeadlessWindow* candidate : driver_.platform().windows()) {
      if (candidate->is_popup() && candidate->parent() == main) {
        open.push_back(candidate);
      }
    }
    return open;
  }

  // Sends the mouse event \a what at \a screen to \a to as the window system
  // does, in its own coordinates; \a exited is the leave (-1, -1, be:exited)
  void send_mouse(HeadlessWindow* to, uint32 what, gfx::Point screen,
                  int32 buttons, bool exited = false) {
    Message message(what);
    const gfx::Rect frame = to->frame();
    (void)message.add_point(
        "where", exited ? gfx::Point{-1, -1}
                        : gfx::Point{screen.x - frame.x0, screen.y - frame.y0});
    (void)message.add_int32("buttons", buttons);
    (void)message.add_int32("modifiers", 0);
    if (what == msg_mouse_down) {
      (void)message.add_int32("clicks", 1);
    }
    if (exited) {
      (void)message.add_bool("be:exited", true);
    }
    EXPECT_TRUE(to->send(message).has_value());
    (void)driver_.wait_for_idle();
  }

  // Whether the tool bar's button \a name is enabled (ViewRef::is_enabled()
  // knows Controls only)
  bool button_enabled(const char* name) {
    return main_window()
        .find(name)
        .with<ImageButton>(
            [](ImageButton& button) { return button.is_enabled(); })
        .value_or(false);
  }

  // The paths of the selected entries, in the order of the rows
  std::string selected() {
    return list()
        .with<BeezerListView>([](BeezerListView& list) {
          std::string paths;
          for (ListEntry* entry : list.selection()) {
            paths += (paths.empty() ? "" : ",") +
                     std::string(entry->full_path.String());
          }
          return paths;
        })
        .value_or("?");
  }

  // Selects the entry with \a path (only it).
  void select(const std::string& path) {
    (void)list().with<BeezerListView>([&path](BeezerListView& list) {
      list.deselect_all();
      for (ListEntry* entry : list.all_entries()) {
        if (path == entry->full_path.String()) {
          list.add_to_selection(entry);
        }
      }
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
    const ViewRef button = alert.find_by_label(label);
    if (!button.is_valid()) {
      return false;
    }
    return driver_.click(button).has_value();
  }

  std::string archive_listing() {
    return shell(temp_.path(), "unzip -Z1 archive.zip");
  }

  // The point in the window at the middle of the row of entry \a path
  gfx::Point row_center(const std::string& path) {
    return list()
        .with<BeezerListView>([&path](BeezerListView& list) {
          for (ListEntry* entry : list.all_entries()) {
            gfx::Rect rect{};
            if (path == entry->full_path.String() &&
                list.get_row_rect(entry, &rect)) {
              return list.scroll_view()->convert_to_window(
                  gfx::Point{40, (rect.y0 + rect.y1) / 2});
            }
          }
          return gfx::Point{-1, -1};
        })
        .value_or(gfx::Point{-1, -1});
  }

  // The files the window dragged to other programs, in the order they were
  // dragged
  std::vector<std::vector<std::string>> dragged_files() {
    std::vector<std::vector<std::string>> drags;
    for (const auto& items : main_window().platform_window()->system_drags()) {
      std::vector<std::string> files;
      for (const auto& item : items) {
        if (item.type != "text/uri-list") {
          continue;
        }
        std::string list(item.data.size(), '\0');
        std::ranges::transform(item.data, list.begin(), [](std::byte byte) {
          return static_cast<char>(byte);
        });
        std::istringstream lines(list);
        for (std::string line; std::getline(lines, line);) {
          if (!line.empty() && line.back() == '\r') {
            line.pop_back();
          }
          if (line.starts_with("file://")) {
            files.push_back(line.substr(7));
          }
        }
      }
      drags.push_back(files);
    }
    return drags;
  }

  UiEnvironment environment_;
  RecordingApp app_;
  // a platform whose drags go on to other programs
  bool platform_ =
      app_
          .use_platform(std::make_unique<platform::HeadlessPlatform>(
              platform::HeadlessPlatform::Options{.system_drag = true}))
          .has_value();
  Driver driver_{app_};
  details::TempDirectory temp_;
  WindowMgr window_mgr_;
  RecentMgr recent_{10, nullptr, rit_file, false};
  RecentMgr extract_{5, nullptr, rit_folder, true};
  std::unique_ptr<RuleMgr> rules_;
  std::string archive_;
  Messenger window_;
};

TEST_F(MainWindowTest, OpensAndListsTheArchive) {
  // What is tested: The window of a real zip archive (a.txt, dir/b.c,
  // dir/sub/c.txt, made with
  //   zip) opened with msg_open_requested.
  // Success criteria: All five entries are listed, the top rows being "dir"
  // before "a.txt"; the
  //   log says loading is done; the window manager has one window titled
  //   archive.zip; Extract is enabled, Delete is not; the window matches the
  //   snapshot "MainWindow".
  // Why it matters: This is the window users see for every archive; folders
  // first, the title and
  //   the states of the commands are what Haiku's Beezer showed, and the
  //   snapshot guards the port's drawing.
  open_archive();
  const std::vector<std::string> entries = listed_entries();
  for (const char* path :
       {"a.txt", "dir", "dir/b.c", "dir/sub", "dir/sub/c.txt"}) {
    EXPECT_NE(std::ranges::find(entries, path), entries.end()) << path;
  }

  // the folders come first, with their entries below them
  auto top = list().with<BeezerListView>([](BeezerListView& list) {
    std::vector<std::string> names;
    names.reserve(static_cast<size_t>(list.count_rows()));
    for (int32 i = 0; i < list.count_rows(); i++) {
      const auto* entry = dynamic_cast<ListEntry*>(list.row_at(i));
      names.emplace_back(entry != nullptr ? entry->full_path.String() : "");
    }
    return names;
  });
  ASSERT_TRUE(top.has_value());
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access): asserted above
  EXPECT_EQ(*top, (std::vector<std::string>{"dir", "a.txt"}));
  EXPECT_NE(log_text().find(str(s_loading_done)), std::string::npos);

  // the window knows the archive: it is in the recent list and the windows menu
  std::vector<WindowMgr::Window> windows = window_mgr_.windows();
  ASSERT_EQ(windows.size(), 1U);
  EXPECT_EQ(windows[0].title, "archive.zip");
  EXPECT_TRUE(button_enabled("MainWindow:Extract"));
  EXPECT_FALSE(button_enabled("MainWindow:Delete"));

  LIBNGUI_EXPECT_IMAGE_SNAPSHOT(main_window(), "MainWindow",
                                details::window_snapshot());
}

TEST_F(MainWindowTest, SelectionEnablesTheCommands) {
  // What is tested: The tool bar's Delete and View buttons as the selection
  // changes. Success criteria: Selecting a.txt enables Delete and View;
  // selecting the folder "dir" alone
  //   disables View and keeps Delete enabled.
  // Why it matters: Commands must be offered only where they can act: viewing a
  // folder would
  //   fail, and a Delete that stayed disabled would leave no way to edit the
  //   archive.
  open_archive();
  select("a.txt");
  ASSERT_TRUE(
      wait_for([this]() { return button_enabled("MainWindow:Delete"); }));
  EXPECT_TRUE(button_enabled("MainWindow:View"));

  // a folder alone can be deleted but not viewed
  select("dir");
  ASSERT_TRUE(
      wait_for([this]() { return !button_enabled("MainWindow:View"); }));
  EXPECT_TRUE(button_enabled("MainWindow:Delete"));
}

TEST_F(MainWindowTest, ExtractsTheArchive) {
  // What is tested: Extracting the whole archive into a folder
  // (msg_extract_to). Success criteria: The log reports extracting done once
  // more, and the folder holds the three
  //   files with their paths and content.
  // Why it matters: Extracting an archive is Beezer's most common use; a
  // missing file, a wrong
  //   path or a log that claimed done too early would mislead the user.
  open_archive();
  const std::string destination = temp_.child("out");
  ASSERT_EQ(create_directory(destination.c_str(), 0755), B_OK);
  const size_t done = in_log(str(s_extracting_done));
  Message extract(msg_extract_to);
  (void)extract.add_string("paths", destination);
  (void)extract.add_bool(dynamic_field, true);
  ASSERT_TRUE(window_.send_message(extract).has_value());

  ASSERT_TRUE(wait_for([&]() {
    return !busy() && in_log(str(s_extracting_done)) > done;
  })) << log_text();
  EXPECT_EQ(read_file(destination + "/a.txt"), "alpha\n");
  EXPECT_EQ(read_file(destination + "/dir/b.c"), "int b;\n");
  EXPECT_EQ(read_file(destination + "/dir/sub/c.txt"), "gamma gamma gamma\n");
}

TEST_F(MainWindowTest, ExtractsTheSelection) {
  // What is tested: Extracting the selection (msg_extract_selected_to) with the
  // folder dir/sub
  //   selected.
  // Success criteria: Only dir/sub/c.txt is extracted, with its path and
  // content; a.txt and
  //   dir/b.c are not.
  // Why it matters: Extracting a folder must take its content along and nothing
  // else, or files
  //   the user did not select would appear or be overwritten.
  open_archive();
  select("dir/sub");
  const std::string destination = temp_.child("out");
  ASSERT_EQ(create_directory(destination.c_str(), 0755), B_OK);
  const size_t done = in_log(str(s_extracting_done));
  Message extract(msg_extract_selected_to);
  (void)extract.add_string("paths", destination);
  (void)extract.add_bool(dynamic_field, true);
  ASSERT_TRUE(window_.send_message(extract).has_value());

  ASSERT_TRUE(wait_for([&]() {
    return !busy() && in_log(str(s_extracting_done)) > done;
  })) << log_text();
  EXPECT_EQ(read_file(destination + "/dir/sub/c.txt"), "gamma gamma gamma\n");
  EXPECT_FALSE(BEntry((destination + "/a.txt").c_str()).Exists());
  EXPECT_FALSE(BEntry((destination + "/dir/b.c").c_str()).Exists());
}

TEST_F(MainWindowTest, ExtractsToAFolderChosenInTheMenu) {
  // What is tested: Actions > Extract to > the archive's folder, chosen with
  // the mouse as the
  //   window system sends it: a click on the title "Actions", the mouse moved
  //   in its menu onto "Extract to", the leave as it goes on (-1, -1,
  //   be:exited), moved in the submenu onto the first path, a click there. Each
  //   menu is a popup of its own and gets the events in its own coordinates.
  // Success criteria: After the leave both menus are still open; the click
  // closes them and
  //   extracts the archive into its folder.
  // Why it matters: The paths of "Extract to" are the quickest way to extract;
  // NewGUI took the
  //   leave for a place on the menu bar, opened the menu beside "Actions" and
  //   closed the submenu before it could be reached (NewGUI#276).
  open_archive();
  WindowRef window = main_window();
  HeadlessWindow* main = window.platform_window();
  ASSERT_NE(main, nullptr);
  const size_t done = in_log(str(s_extracting_done));

  const gfx::Point actions = menu_item_middle(window, {str(s_actions)});
  send_mouse(main, msg_mouse_moved, actions, 0);
  send_mouse(main, msg_mouse_down, actions, 1);
  send_mouse(main, msg_mouse_up, actions, 0);
  ASSERT_EQ(popups_of(main).size(), 1U);
  HeadlessWindow* menu = popups_of(main)[0];
  send_mouse(menu, msg_mouse_moved,
             menu_item_middle(window, {str(s_actions), str(s_extract_to)}), 0);
  ASSERT_EQ(popups_of(main).size(), 2U);
  HeadlessWindow* submenu = popups_of(main)[1];
  send_mouse(menu, msg_mouse_moved, {}, 0, true);
  const size_t after_leave = popups_of(main).size();
  const gfx::Point folder =
      menu_item_middle(window, {str(s_actions), str(s_extract_to), ""});
  send_mouse(submenu, msg_mouse_moved, folder, 0);
  send_mouse(submenu, msg_mouse_down, folder, 1);
  send_mouse(submenu, msg_mouse_up, folder, 0);

  EXPECT_EQ(after_leave, 2U);
  EXPECT_TRUE(popups_of(main).empty());
  ASSERT_TRUE(wait_for([&]() {
    return !busy() && in_log(str(s_extracting_done)) > done;
  })) << log_text();
  EXPECT_EQ(read_file(temp_.child("a.txt")), "alpha\n");
  EXPECT_EQ(read_file(temp_.child("dir/sub/c.txt")), "gamma gamma gamma\n");
}

TEST_F(MainWindowTest, TestsTheArchive) {
  // What is tested: The Test command (msg_actions_test) of the window.
  // Success criteria: A "Result" alert appears and is confirmed; the log holds
  // the testing and
  //   the testing-done lines.
  // Why it matters: The alert and the log are how the user learns whether the
  // archive is intact;
  //   without them the test's outcome would stay unknown.
  open_archive();
  ASSERT_TRUE(window_.send_message(msg_actions_test).has_value());
  ASSERT_TRUE(answer("Result", str(s_ok)));
  EXPECT_NE(log_text().find(str(s_testing_archive)), std::string::npos);
  EXPECT_NE(log_text().find(str(s_testing_done)), std::string::npos);
}

TEST_F(MainWindowTest, DeletesAfterAsking) {
  // What is tested: Deleting the selected folder dir/sub (msg_actions_delete),
  // confirmed in the
  //   warning alert.
  // Success criteria: The list drops to three entries, without dir/sub/c.txt;
  // unzip's listing has
  //   no dir/sub/c.txt but still dir/b.c.
  // Why it matters: Deleting changes the archive on disk: it must happen only
  // after asking,
  //   remove exactly the selection, and the list must show what the archive
  //   then holds.
  open_archive();
  select("dir/sub");
  ASSERT_TRUE(window_.send_message(msg_actions_delete).has_value());
  ASSERT_TRUE(answer("Warning", str(s_yes_delete)));

  ASSERT_TRUE(
      wait_for([this]() { return !busy() && listed_entries().size() == 3; }));
  const std::vector<std::string> entries = listed_entries();
  EXPECT_EQ(std::ranges::find(entries, "dir/sub/c.txt"), entries.end());
  const std::string listing = archive_listing();
  EXPECT_EQ(listing.find("dir/sub/c.txt"), std::string::npos) << listing;
  EXPECT_NE(listing.find("dir/b.c"), std::string::npos) << listing;
}

TEST_F(MainWindowTest, KeepsTheArchiveWhenDeleteIsDeclined) {
  // What is tested: Deleting a.txt, declined in the warning alert.
  // Success criteria: The list keeps its five entries and the archive still
  // holds a.txt. Why it matters: "No" must leave the archive untouched;
  // deleting anyway would destroy data the
  //   user chose to keep.
  open_archive();
  select("a.txt");
  ASSERT_TRUE(window_.send_message(msg_actions_delete).has_value());
  ASSERT_TRUE(answer("Warning", str(s_no_dont_delete)));
  ASSERT_TRUE(wait_for([this]() { return !busy(); }));
  EXPECT_EQ(listed_entries().size(), 5U);
  EXPECT_NE(archive_listing().find("a.txt"), std::string::npos);
}

TEST_F(MainWindowTest, AddsFilesAtTheTop) {
  // What is tested: Adding a file (msg_add) with nothing selected.
  // Success criteria: The log reports adding done once more; new.txt is in the
  // list and in the
  //   archive.
  // Why it matters: Adding files is how archives are edited in Beezer; the list
  // and the archive
  //   must agree afterwards.
  open_archive();
  const size_t done = in_log(str(s_adding_done));
  write_file(temp_.child("new.txt"), "new\n");
  Message add(msg_add);
  (void)add.add_string("paths", temp_.child("new.txt"));
  ASSERT_TRUE(window_.send_message(add).has_value());

  ASSERT_TRUE(wait_for([this, done]() {
    return !busy() && in_log(str(s_adding_done)) > done;
  })) << log_text();
  const std::vector<std::string> entries = listed_entries();
  EXPECT_NE(std::ranges::find(entries, "new.txt"), entries.end());
  EXPECT_NE(archive_listing().find("new.txt"), std::string::npos);
}

TEST_F(MainWindowTest, AddsFilesIntoTheSelectedFolder) {
  // What is tested: Adding a file (msg_add) with the folder dir/sub selected.
  // Success criteria: The file is in the list and in the archive as
  // dir/sub/d.txt. Why it matters: Beezer adds into the selected folder, as on
  // Haiku; adding at the top instead
  //   would put the file where the user did not want it.
  open_archive();
  const size_t done = in_log(str(s_adding_done));
  select("dir/sub");
  write_file(temp_.child("d.txt"), "delta\n");
  Message add(msg_add);
  (void)add.add_string("paths", temp_.child("d.txt"));
  ASSERT_TRUE(window_.send_message(add).has_value());

  ASSERT_TRUE(wait_for([this, done]() {
    return !busy() && in_log(str(s_adding_done)) > done;
  })) << log_text();
  const std::vector<std::string> entries = listed_entries();
  EXPECT_NE(std::ranges::find(entries, "dir/sub/d.txt"), entries.end());
  EXPECT_NE(archive_listing().find("dir/sub/d.txt"), std::string::npos);
}

TEST_F(MainWindowTest, AsksBeforeReplacingAFile) {
  // What is tested: Adding a file named like an entry of the archive (a.txt),
  // answering the
  //   question first with Skip, then with Replace.
  // Success criteria: After Skip nothing is added (no new adding-done line) and
  // a.txt still holds
  //   "alpha"; after Replace adding is done and a.txt holds "replaced".
  // Why it matters: Replacing an entry loses its old content, so it must be
  // asked, and Skip must
  //   leave the archive as it was.
  open_archive();
  const size_t done = in_log(str(s_adding_done));
  ASSERT_EQ(create_directory(temp_.child("again").c_str(), 0755), B_OK);
  write_file(temp_.child("again/a.txt"), "replaced\n");
  Message add(msg_add);
  (void)add.add_string("paths", temp_.child("again/a.txt"));
  ASSERT_TRUE(window_.send_message(add).has_value());

  // skipping the only file adds nothing
  ASSERT_TRUE(answer("Confirm", str(s_skip)));
  ASSERT_TRUE(wait_for([this]() { return !busy(); }));
  EXPECT_EQ(in_log(str(s_adding_done)), done);
  EXPECT_EQ(shell(temp_.path(), "unzip -p archive.zip a.txt"), "alpha\n");

  // replacing it adds it
  ASSERT_TRUE(window_.send_message(add).has_value());
  ASSERT_TRUE(answer("Confirm", str(s_replace)));
  ASSERT_TRUE(wait_for([this, done]() {
    return !busy() && in_log(str(s_adding_done)) > done;
  })) << log_text();
  EXPECT_EQ(shell(temp_.path(), "unzip -p archive.zip a.txt"), "replaced\n");
}

TEST_F(MainWindowTest, DragsEntriesOutAsFiles) {
  // What is tested: Dragging rows out of the window to other programs (a
  // headless platform with
  //   system drags): first a.txt, then dir/sub/c.txt.
  // Success criteria: Two drags, each with one file:// URI in a text/uri-list:
  // first a.txt with
  //   its content; then, with full paths (the default), the top folder "dir"
  //   holding sub/c.txt but not b.c.
  // Why it matters: Dragging entries into a file manager extracts them; on
  // Linux this goes
  //   through the system's drag and drop as a URI list instead of Haiku's drag
  //   messages, and dragging more than the entry would scatter unwanted files.
  ASSERT_TRUE(platform_);
  open_archive();

  // a file at the top, then a file in a folder: with full paths (the default)
  // its top folder
  const gfx::Point a = row_center("a.txt");
  ASSERT_TRUE(
      driver_.drag(main_window(), a, {a.x + 900, a.y + 900}).has_value());
  ASSERT_TRUE(wait_for([this]() { return dragged_files().size() == 1; }));
  const gfx::Point c = row_center("dir/sub/c.txt");
  ASSERT_TRUE(
      driver_.drag(main_window(), c, {c.x + 900, c.y + 900}).has_value());
  ASSERT_TRUE(wait_for([this]() { return dragged_files().size() == 2; }));

  const std::vector<std::vector<std::string>> drags = dragged_files();
  ASSERT_EQ(drags[0].size(), 1U);
  EXPECT_EQ(std::filesystem::path(drags[0][0]).filename(), "a.txt");
  EXPECT_EQ(read_file(drags[0][0]), "alpha\n");
  ASSERT_EQ(drags[1].size(), 1U);
  EXPECT_EQ(std::filesystem::path(drags[1][0]).filename(), "dir");
  EXPECT_EQ(read_file(drags[1][0] + "/sub/c.txt"), "gamma gamma gamma\n");
  EXPECT_FALSE(BEntry((drags[1][0] + "/b.c").c_str()).Exists())
      << "only what was dragged";
}

TEST_F(MainWindowTest, AddsFilesDroppedOnAFolder) {
  // What is tested: A file dropped on the row of dir/sub as from the file
  // manager (kDropBegin,
  //   kDropPosition, kDropFile, kDropComplete), confirmed in the alert.
  // Success criteria: The log reports adding done once more; e.txt is in the
  // list and in the
  //   archive as dir/sub/e.txt.
  // Why it matters: Dropping files on a folder row is the quick way to add them
  // where they
  //   belong; a drop that added at the top or not at all would defeat it.
  open_archive();
  const size_t done = in_log(str(s_adding_done));
  write_file(temp_.child("e.txt"), "epsilon\n");

  // files from the file manager, dropped on the row of dir/sub
  const gfx::Point where = row_center("dir/sub");
  auto event = [&](uint32 what, const char* path = nullptr) {
    Message message(what);
    (void)message.add_point("where", where);
    if (path != nullptr) {
      (void)message.add_string("path", path);
    }
    ASSERT_TRUE(window_.send_message(message).has_value());
  };
  event(msg_drop_begin);
  event(msg_drop_position);
  event(msg_drop_file, temp_.child("e.txt").c_str());
  event(msg_drop_complete);
  ASSERT_TRUE(answer("confirm", str(s_yes_add)));

  ASSERT_TRUE(wait_for([this, done]() {
    return !busy() && in_log(str(s_adding_done)) > done;
  })) << log_text();
  const std::vector<std::string> entries = listed_entries();
  EXPECT_NE(std::ranges::find(entries, "dir/sub/e.txt"), entries.end());
  EXPECT_NE(archive_listing().find("dir/sub/e.txt"), std::string::npos);
}

TEST_F(MainWindowTest, ShowsTheCommentAndSavesIt) {
  // What is tested: An archive with a zip comment: the comment window that
  // opens with it, and
  //   saving an edited comment.
  // Success criteria: The comment window shows "the old comment" and the file
  // name archive.zip;
  //   after editing and Save, unzip -z shows "the new comment" and the window
  //   closes.
  // Why it matters: The comment must be shown when the archive opens and saved
  // into the archive
  //   file, not only into the window's text.
  shell(temp_.path(), "echo 'the old comment' | zip -qz archive.zip");
  open(archive_);

  // a comment shows when the archive opens
  WindowRef comment;
  ASSERT_TRUE(wait_for([&]() {
    comment = driver_.window(str(s_comment_window_title));
    return comment.is_valid();
  }));
  const ViewRef text = comment.find("CommentWindow:TextView");
  EXPECT_NE(text.with<widgets::TextView>([](widgets::TextView& view) {
                  return std::string(view.text());
                })
                .value_or(std::string())
                .find("the old comment"),
            std::string::npos);
  EXPECT_EQ(comment.find("CommentWindow:FileNameView").text(), "archive.zip");

  // saving writes it into the archive
  (void)text.with<widgets::TextView>([](widgets::TextView& view) {
    view.set_text("the new comment");
    return true;
  });
  ASSERT_TRUE(driver_.click(comment.find_by_label(str(s_comment_window_save)))
                  .has_value());
  ASSERT_TRUE(wait_for([this]() {
    return shell(temp_.path(), "unzip -z archive.zip")
               .find("the new comment") != std::string::npos;
  })) << shell(temp_.path(), "unzip -z archive.zip");
  EXPECT_TRUE(details::wait_until_closed(comment));
}

TEST_F(MainWindowTest, ShowsTheArchiveInformation) {
  // What is tested: The archive information window (msg_file_archive_info).
  // Success criteria: It shows the file name archive.zip, 3 files, 2 folders, 5
  // entries in total,
  //   a type starting with "zip", the archive's folder as path and an original
  //   size with "31" (the bytes of the three files); it closes on request.
  // Why it matters: The information window is where the user checks an
  // archive's size and
  //   content; wrong counts or sizes would misinform them.
  open_archive();
  ASSERT_TRUE(window_.send_message(msg_file_archive_info).has_value());
  WindowRef info;
  ASSERT_TRUE(wait_for([&]() {
    info = driver_.window(str(s_ark_info_window_title));
    return info.is_valid();
  }));
  EXPECT_EQ(info.find("ArkInfoWindow:FileNameView").text(), "archive.zip");
  EXPECT_EQ(info.find("ArkInfoWindow:FileCountStr").text(), "3");
  EXPECT_EQ(info.find("ArkInfoWindow:FolderCountStr").text(), "2");
  EXPECT_EQ(info.find("ArkInfoWindow:TotalCountStr").text(), "5");
  EXPECT_EQ(info.find("ArkInfoWindow:TypeStr").text().rfind("zip", 0), 0U);
  EXPECT_EQ(info.find("ArkInfoWindow:PathStr").text(), temp_.path());
  EXPECT_NE(info.find("ArkInfoWindow:OriginalSizeStr").text().find("31"),
            std::string::npos);
  ASSERT_TRUE(info.platform_window()->request_close().has_value());
  EXPECT_TRUE(details::wait_until_closed(info));
}

TEST_F(MainWindowTest, SearchesFromTheSearchWindow) {
  // What is tested: The search window: "txt" over all entries, then the search
  // window opened
  //   again.
  // Success criteria: Search is disabled until there is text; after searching,
  // the window closes,
  //   dir/sub/c.txt and a.txt are selected and the log says searching is done;
  //   the next search window has "txt" again.
  // Why it matters: Searching selects the entries the user then extracts or
  // deletes; a wrong
  //   selection would act on the wrong files, and keeping the last search saves
  //   typing it again.
  open_archive();
  ASSERT_TRUE(window_.send_message(msg_actions_search_archive).has_value());
  WindowRef search;
  ASSERT_TRUE(wait_for([&]() {
    search = driver_.window(str(s_search_window_title));
    return search.is_valid();
  }));
  EXPECT_EQ(search.find("SearchWindow:FileNameView").text(), "archive.zip");
  EXPECT_FALSE(search.find("SearchWindow:SearchBtn").is_enabled())
      << "nothing to search for yet";

  // "txt" contained in the names of all entries (the default match is
  // "contains")
  ASSERT_TRUE(driver_.type(search.find("SearchWindow:SearchTextControl"), "txt")
                  .has_value());
  ASSERT_TRUE(
      driver_.click(search.find("SearchWindow:AllEntriesOpt")).has_value());
  ASSERT_TRUE(driver_.click(search.find("SearchWindow:SearchBtn")).has_value());

  // the window closes (it is not persistent) and the entries are selected
  EXPECT_TRUE(details::wait_until_closed(search));
  EXPECT_TRUE(wait_for([this]() {
    return selected() == "dir/sub/c.txt,a.txt";
  })) << selected();
  EXPECT_NE(log_text().find(str(s_searching_done)), std::string::npos);

  // the next search window has the settings of the last
  ASSERT_TRUE(window_.send_message(msg_actions_search_archive).has_value());
  ASSERT_TRUE(wait_for([&]() {
    search = driver_.window(str(s_search_window_title));
    return search.is_valid();
  }));
  EXPECT_EQ(search.find("SearchWindow:SearchTextControl")
                .with<widgets::TextField>([](widgets::TextField& control) {
                  return std::string(control.text());
                })
                .value_or("?"),
            "txt");
  ASSERT_TRUE(search.platform_window()->request_close().has_value());
  EXPECT_TRUE(details::wait_until_closed(search));
}

TEST_F(MainWindowTest, SearchesByEachKindOfExpression) {
  // What is tested: msg_search with each kind of expression (starts with, ends
  // with, contains,
  //   glob, regular expression), inverted, and within the selection deselecting
  //   what does not match; then an invalid regular expression.
  // Success criteria: Each search selects exactly the expected entries (case
  // ignored, so "C"
  //   finds dir/sub/c.txt); "(a" shows an error alert and keeps the selection.
  // Why it matters: Each kind is a code path of its own; a broken one would
  // select entries that
  //   the user then extracts or deletes, and a bad expression must not clear
  //   the selection.
  open_archive();
  auto search = [this](int32 type, const char* expression, bool invert = false,
                       bool in_selection = false, bool deselect = false) {
    Message message(msg_search);
    (void)message.add_int32(expr_type_field, type);
    (void)message.add_string(expr_field, expression);
    (void)message.add_int32(search_field_field, field_name);
    (void)message.add_bool(ignore_case_field, true);
    (void)message.add_bool(invert_selection_field, invert);
    (void)message.add_bool(add_to_selection_field, deselect);
    (void)message.add_bool(search_selection_field, in_selection);
    (void)message.add_bool(all_files_field, true);
    EXPECT_TRUE(window_.send_message(message).has_value());
    (void)driver_.wait_for_idle();
    return selected();
  };

  EXPECT_EQ(search(kStartsWith, "C"), "dir/sub/c.txt") << "ignoring case";
  EXPECT_EQ(search(kEndsWith, ".c"), "dir/b.c");
  EXPECT_EQ(search(kContains, "ub"), "dir/sub");
  EXPECT_EQ(search(kGlobMatch, "*.txt"), "dir/sub/c.txt,a.txt");
  EXPECT_EQ(search(kRegexpMatch, "^[ab]\\."), "dir/b.c,a.txt");
  EXPECT_EQ(search(kGlobMatch, "*.txt", true), "dir,dir/sub,dir/b.c");
  // in the selection, deselecting what does not match
  EXPECT_EQ(search(kContains, "b", false, true, true), "dir/sub,dir/b.c");

  // a wrong regular expression is told, the selection stays
  EXPECT_EQ(search(kRegexpMatch, "(a"), "dir/sub,dir/b.c");
  ASSERT_TRUE(answer("Error", str(s_ok)));
}

TEST_F(MainWindowTest, CreatesAFolderInTheArchive) {
  // What is tested: Creating a folder (msg_actions_create_folder) in the
  // selected folder dir/sub,
  //   its name typed into the input alert; then a folder named like one that
  //   exists in dir.
  // Success criteria: The alert's title names dir/sub; after Create the list
  // has dir/sub/new and
  //   unzip shows dir/sub/new/; creating "sub" in dir ends in an error alert.
  // Why it matters: The new folder must land in the selected folder of the
  // archive file itself,
  //   and a duplicate must be refused instead of making two entries with one
  //   path.
  open_archive();
  auto ask_for_name = [this]() {
    WindowRef ask;
    EXPECT_TRUE(wait_for([&]() {
      for (const WindowRef& window : driver_.windows()) {
        if (window.find("InputAlert:Input").is_valid()) {
          ask = window;
        }
      }
      return ask.is_valid();
    }));
    return ask;
  };

  // a new folder in dir/sub
  select("dir/sub");
  ASSERT_TRUE(window_.send_message(msg_actions_create_folder).has_value());
  WindowRef ask = ask_for_name();
  ASSERT_TRUE(ask.is_valid());
  EXPECT_NE(ask.title().find("dir/sub"), std::string::npos) << ask.title();
  ASSERT_TRUE(driver_.type(ask.find("InputAlert:Input"), "new").has_value());
  ASSERT_TRUE(driver_.click(ask.find_by_label(str(s_create))).has_value());
  ASSERT_TRUE(wait_for([this]() {
    const std::vector<std::string> entries = listed_entries();
    return std::ranges::find(entries, "dir/sub/new") != entries.end();
  }));
  EXPECT_NE(archive_listing().find("dir/sub/new/"), std::string::npos)
      << archive_listing();

  // a folder that is there already is refused
  select("dir");
  ASSERT_TRUE(window_.send_message(msg_actions_create_folder).has_value());
  ask = ask_for_name();
  ASSERT_TRUE(driver_.type(ask.find("InputAlert:Input"), "sub").has_value());
  ASSERT_TRUE(driver_.click(ask.find_by_label(str(s_create))).has_value());
  ASSERT_TRUE(answer("Error", str(s_ok)));
}

TEST_F(MainWindowTest, TogglesTheBarsAndTheLog) {
  // What is tested: Hiding and showing the tool bar (msg_toggle_toolbar) and
  // the log
  //   (msg_toggle_log).
  // Success criteria: Hiding the tool bar shrinks it below half its height;
  // hiding the log grows
  //   the list by more than 100 pixels; showing both again restores the tool
  //   bar's height.
  // Why it matters: The port lays the window out with NewGUI; if hiding did not
  // give the room to
  //   the list or showing did not restore the bar, the window would keep gaps
  //   or a cut-off tool bar.
  open_archive();
  const std::optional<gfx::Rect> tool_bar_frame =
      main_window().find("MainWindow:ToolBar").frame();
  const std::optional<gfx::Rect> list_frame = list().frame();
  ASSERT_TRUE(tool_bar_frame.has_value());
  ASSERT_TRUE(list_frame.has_value());
  // Both asserted above
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
  const float tool_bar_height = tool_bar_frame->height();
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
  const float list_height = list_frame->height();

  ASSERT_TRUE(window_.send_message(msg_toggle_toolbar).has_value());
  ASSERT_TRUE(wait_for([&]() {
    return main_window().find("MainWindow:ToolBar").frame()->height() <
           tool_bar_height / 2;
  }));

  ASSERT_TRUE(window_.send_message(msg_toggle_log).has_value());
  ASSERT_TRUE(
      wait_for([&]() { return list().frame()->height() > list_height + 100; }));

  ASSERT_TRUE(window_.send_message(msg_toggle_toolbar).has_value());
  ASSERT_TRUE(window_.send_message(msg_toggle_log).has_value());
  ASSERT_TRUE(wait_for([&]() {
    return main_window().find("MainWindow:ToolBar").frame()->height() ==
           tool_bar_height;
  }));
}

TEST_F(MainWindowTest, ClosesForAFileItCannotOpen) {
  // What is tested: Opening notes.xyz, a file that is no archive.
  // Success criteria: An error alert appears, the window closes and the
  // application receives
  //   msg_unreg_window.
  // Why it matters: An unknown file must not leave an empty window behind, and
  // the application
  //   must hear that the window is gone (msg_unreg_window), since that is how
  //   it knows when to quit.
  write_file(temp_.child("notes.xyz"), "not an archive\n");
  open(temp_.child("notes.xyz"));

  // the alert says so, the window closes and tells the application
  WindowRef alert;
  ASSERT_TRUE(wait_for([&]() {
    alert = driver_.window("error");
    return alert.is_valid();
  }));
  ASSERT_TRUE(wait_for([this]() { return !window_.is_valid(); }));
  EXPECT_TRUE(wait_for([this]() {
    const std::vector<uint32> commands = app_.commands();
    return std::ranges::find(commands, msg_unreg_window) != commands.end();
  }));
  ASSERT_TRUE(driver_.click(alert.find_by_label(str(s_ok))).has_value());
}

}  // namespace

}  // namespace beezer_app
