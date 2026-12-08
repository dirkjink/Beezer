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
#include <beezer/log_text_view.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/private/ui_test.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/rule_mgr.hpp>
#include <beezer/window_mgr.hpp>

#include <Directory.h>
#include <Entry.h>
#include <gtest/gtest.h>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuBar.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/Window.hpp>
#include <libngui/platform/HeadlessPlatform.hpp>
#include <libngui/test/Driver.hpp>
#include <libngui/test/GTest.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>

#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

namespace {

using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;
using ngui::platform::HeadlessWindow;

void WriteFile(const std::string& path, const std::string& content) {
  std::ofstream out(path, std::ios::binary);
  out << content;
}

std::string ReadFile(const std::string& path) {
  // (not through a stringstream: Beezer's str() macro would take its str())
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
}

// The output of a command run in \a directory
std::string Shell(const std::string& directory, const std::string& command) {
  std::string output;
  const std::string line = "cd '" + directory + "' && " + command + " 2>&1";
  if (FILE* pipe = popen(line.c_str(), "r")) {
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
      output += buffer;
    }
    pclose(pipe);
  }
  return output;
}

class MainWindowTest : public testing::Test {
 protected:
  void SetUp() override {
    if (Shell("/", "command -v zip && command -v unzip").find("unzip") ==
        std::string::npos) {
      GTEST_SKIP() << "zip and unzip are missing";
    }

    // the dates of the files are fixed and shown in UTC, so that the window
    // looks the same everywhere
    setenv("TZ", "UTC", 1);
    tzset();

    for (Preferences* prefs :
         {&_prefs_state, &_prefs_windows, &_prefs_extract, &_prefs_add,
          &_prefs_paths, &_prefs_misc, &_prefs_interface}) {
      prefs->MakeEmpty();
    }
    // the tests open no file manager after extracting
    (void)_prefs_extract.SetBool(kPfOpen, false);

    ASSERT_EQ(create_directory(fTemp.Child("settings").c_str(), 0755), B_OK);
    SetSettingsDirectory(fTemp.Child("settings").c_str());
    BDirectory settings(fTemp.Child("settings").c_str());
    fRules = std::make_unique<RuleMgr>(&settings, K_RULE_FILE);

    ASSERT_EQ(create_directory(fTemp.Child("source/dir/sub").c_str(), 0755),
              B_OK);
    WriteFile(fTemp.Child("source/a.txt"), "alpha\n");
    WriteFile(fTemp.Child("source/dir/b.c"), "int b;\n");
    WriteFile(fTemp.Child("source/dir/sub/c.txt"), "gamma gamma gamma\n");
    // 2023-07-12 08:32 UTC
    const struct timeval date[2] = {{1689150720, 0}, {1689150720, 0}};
    for (const char* path : {"a.txt", "dir/b.c", "dir/sub/c.txt"}) {
      ASSERT_EQ(
          utimes(fTemp.Child(std::string("source/") + path).c_str(), date), 0);
    }
    fArchive = fTemp.Child("archive.zip");
    Shell(fTemp.Child("source"),
          "TZ=UTC zip -qrX '" + fArchive + "' a.txt dir");
    ASSERT_TRUE(BEntry(fArchive.c_str()).Exists());
  }

  void TearDown() override {
    if (fWindow.IsValid()) {
      (void)fWindow.SendMessage(kQuitRequested);
      for (int i = 0; i < 500 && fWindow.IsValid(); i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
    }
    SetSettingsDirectory(NULL);
  }

  // Opens the archive in a window as the application does and waits until it is
  // listed.
  void Open(const std::string& path) {
    auto window =
        std::make_unique<MainWindow>(gfx::Rect{0, 0, 711, 501}, &fWindowMgr,
                                     &fRecent, &fExtract, fRules.get());
    window->LoadDefaultSettings();
    window->Show();
    fWindow = *BLooper::Run(std::move(window));
    fWindowMgr.AddWindow(fWindow, str(S_UNTITLED));
    BMessage open(M_OPEN_REQUESTED);
    (void)open.AddString(kPath, path);
    ASSERT_TRUE(fWindow.SendMessage(open).has_value());
  }

  void OpenArchive() {
    Open(fArchive);
    ASSERT_TRUE(WaitFor([this]() { return Entries().size() == 5 && !Busy(); }));
  }

  WindowRef Window() {
    return fDriver.Window(std::filesystem::path(fArchive).filename().string());
  }

  ViewRef List() { return Window().Find("MainWindow:ListView"); }

  // Waits until \a condition holds, with the windows idle.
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

  // The paths of the entries in the list
  std::vector<std::string> Entries() {
    return List()
        .With<BeezerListView>([](BeezerListView& list) {
          std::vector<std::string> paths;
          for (ListEntry* entry : list.AllEntries()) {
            paths.push_back(entry->m_fullPath.String());
          }
          return paths;
        })
        .value_or(std::vector<std::string>());
  }

  bool Busy() {
    return List()
        .With<BeezerListView>([](BeezerListView& list) {
          return static_cast<MainWindow*>(list.Window())->IsBusy();
        })
        .value_or(true);
  }

  std::string Log() {
    return Window()
        .Find("MainWindow:LogTextView")
        .With<BTextView>(
            [](BTextView& text) { return std::string(text.Text()); })
        .value_or(std::string());
  }

  // How often \a text is in the log
  size_t InLog(const char* text) {
    const std::string log = Log();
    size_t count = 0;
    for (size_t at = log.find(text); at != std::string::npos;
         at = log.find(text, at + 1)) {
      count++;
    }
    return count;
  }

  // Whether the tool bar's button \a name is enabled (ViewRef::IsEnabled()
  // knows BControls only)
  bool ButtonEnabled(const char* name) {
    return Window()
        .Find(name)
        .With<ImageButton>(
            [](ImageButton& button) { return button.IsEnabled(); })
        .value_or(false);
  }

  // The paths of the selected entries, in the order of the rows
  std::string Selected() {
    return List()
        .With<BeezerListView>([](BeezerListView& list) {
          std::string paths;
          for (ListEntry* entry : list.Selection()) {
            paths += (paths.empty() ? "" : ",") +
                     std::string(entry->m_fullPath.String());
          }
          return paths;
        })
        .value_or("?");
  }

  // Selects the entry with \a path (only it).
  void Select(const std::string& path) {
    (void)List().With<BeezerListView>([&path](BeezerListView& list) {
      list.DeselectAll();
      for (ListEntry* entry : list.AllEntries()) {
        if (path == entry->m_fullPath.String()) {
          list.AddToSelection(entry);
        }
      }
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
    ViewRef button = alert.FindByLabel(label);
    if (!button.IsValid()) {
      return false;
    }
    return fDriver.Click(button).has_value();
  }

  std::string ArchiveListing() {
    return Shell(fTemp.Path(), "unzip -Z1 archive.zip");
  }

  // The point in the window at the middle of the row of entry \a path
  gfx::Point RowCenter(const std::string& path) {
    return List()
        .With<BeezerListView>([&path](BeezerListView& list) {
          for (ListEntry* entry : list.AllEntries()) {
            gfx::Rect rect;
            if (path == entry->m_fullPath.String() &&
                list.GetRowRect(entry, &rect)) {
              return list.ScrollView()->ConvertToWindow(
                  gfx::Point{40, (rect.y0 + rect.y1) / 2});
            }
          }
          return gfx::Point{-1, -1};
        })
        .value_or(gfx::Point{-1, -1});
  }

  // The files the window dragged to other programs, in the order they were
  // dragged
  std::vector<std::vector<std::string>> DraggedFiles() {
    std::vector<std::vector<std::string>> drags;
    for (const auto& items : Window().PlatformWindow()->SystemDrags()) {
      std::vector<std::string> files;
      for (const auto& item : items) {
        if (item.type != "text/uri-list") {
          continue;
        }
        std::string list(reinterpret_cast<const char*>(item.data.data()),
                         item.data.size());
        std::istringstream lines(list);
        for (std::string line; std::getline(lines, line);) {
          if (!line.empty() && line.back() == '\r') {
            line.pop_back();
          }
          if (line.rfind("file://", 0) == 0) {
            files.push_back(line.substr(7));
          }
        }
      }
      drags.push_back(files);
    }
    return drags;
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  // a platform whose drags go on to other programs
  bool fPlatform =
      fApp
          .UsePlatform(std::make_unique<platform::HeadlessPlatform>(
              platform::HeadlessPlatform::Options{.systemDrag = true}))
          .has_value();
  Driver fDriver{fApp};
  TempDirectory fTemp;
  WindowMgr fWindowMgr;
  RecentMgr fRecent{10, nullptr, ritFile, false};
  RecentMgr fExtract{5, nullptr, ritFolder, true};
  std::unique_ptr<RuleMgr> fRules;
  std::string fArchive;
  BMessenger fWindow;
};

TEST_F(MainWindowTest, OpensAndListsTheArchive) {
  // What is tested: The window of a real zip archive (a.txt, dir/b.c,
  // dir/sub/c.txt, made with
  //   zip) opened with M_OPEN_REQUESTED.
  // Success criteria: All five entries are listed, the top rows being "dir"
  // before "a.txt"; the
  //   log says loading is done; the window manager has one window titled
  //   archive.zip; Extract is enabled, Delete is not; the window matches the
  //   snapshot "MainWindow".
  // Why it matters: This is the window users see for every archive; folders
  // first, the title and
  //   the states of the commands are what Haiku's Beezer showed, and the
  //   snapshot guards the port's drawing.
  OpenArchive();
  const std::vector<std::string> entries = Entries();
  for (const char* path :
       {"a.txt", "dir", "dir/b.c", "dir/sub", "dir/sub/c.txt"}) {
    EXPECT_NE(std::find(entries.begin(), entries.end(), path), entries.end())
        << path;
  }

  // the folders come first, with their entries below them
  auto top = List().With<BeezerListView>([](BeezerListView& list) {
    std::vector<std::string> names;
    names.reserve(static_cast<size_t>(list.CountRows()));
    for (int32 i = 0; i < list.CountRows(); i++) {
      names.push_back(
          static_cast<ListEntry*>(list.RowAt(i))->m_fullPath.String());
    }
    return names;
  });
  ASSERT_TRUE(top.has_value());
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access): asserted above
  EXPECT_EQ(*top, (std::vector<std::string>{"dir", "a.txt"}));
  EXPECT_NE(Log().find(str(S_LOADING_DONE)), std::string::npos);

  // the window knows the archive: it is in the recent list and the windows menu
  std::vector<WindowMgr::Window> windows = fWindowMgr.Windows();
  ASSERT_EQ(windows.size(), 1u);
  EXPECT_EQ(windows[0].title, "archive.zip");
  EXPECT_TRUE(ButtonEnabled("MainWindow:Extract"));
  EXPECT_FALSE(ButtonEnabled("MainWindow:Delete"));

  EXPECT_IMAGE_SNAPSHOT(Window(), "MainWindow", beezer_test::WindowSnapshot());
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
  OpenArchive();
  Select("a.txt");
  ASSERT_TRUE(WaitFor([this]() { return ButtonEnabled("MainWindow:Delete"); }));
  EXPECT_TRUE(ButtonEnabled("MainWindow:View"));

  // a folder alone can be deleted but not viewed
  Select("dir");
  ASSERT_TRUE(WaitFor([this]() { return !ButtonEnabled("MainWindow:View"); }));
  EXPECT_TRUE(ButtonEnabled("MainWindow:Delete"));
}

TEST_F(MainWindowTest, ExtractsTheArchive) {
  // What is tested: Extracting the whole archive into a folder (M_EXTRACT_TO).
  // Success criteria: The log reports extracting done once more, and the folder
  // holds the three
  //   files with their paths and content.
  // Why it matters: Extracting an archive is Beezer's most common use; a
  // missing file, a wrong
  //   path or a log that claimed done too early would mislead the user.
  OpenArchive();
  const std::string destination = fTemp.Child("out");
  ASSERT_EQ(create_directory(destination.c_str(), 0755), B_OK);
  const size_t done = InLog(str(S_EXTRACTING_DONE));
  BMessage extract(M_EXTRACT_TO);
  (void)extract.AddString("paths", destination);
  (void)extract.AddBool(kDynamic, true);
  ASSERT_TRUE(fWindow.SendMessage(extract).has_value());

  ASSERT_TRUE(WaitFor([&]() {
    return !Busy() && InLog(str(S_EXTRACTING_DONE)) > done;
  })) << Log();
  EXPECT_EQ(ReadFile(destination + "/a.txt"), "alpha\n");
  EXPECT_EQ(ReadFile(destination + "/dir/b.c"), "int b;\n");
  EXPECT_EQ(ReadFile(destination + "/dir/sub/c.txt"), "gamma gamma gamma\n");
}

TEST_F(MainWindowTest, ExtractsTheSelection) {
  // What is tested: Extracting the selection (M_EXTRACT_SELECTED_TO) with the
  // folder dir/sub
  //   selected.
  // Success criteria: Only dir/sub/c.txt is extracted, with its path and
  // content; a.txt and
  //   dir/b.c are not.
  // Why it matters: Extracting a folder must take its content along and nothing
  // else, or files
  //   the user did not select would appear or be overwritten.
  OpenArchive();
  Select("dir/sub");
  const std::string destination = fTemp.Child("out");
  ASSERT_EQ(create_directory(destination.c_str(), 0755), B_OK);
  const size_t done = InLog(str(S_EXTRACTING_DONE));
  BMessage extract(M_EXTRACT_SELECTED_TO);
  (void)extract.AddString("paths", destination);
  (void)extract.AddBool(kDynamic, true);
  ASSERT_TRUE(fWindow.SendMessage(extract).has_value());

  ASSERT_TRUE(WaitFor([&]() {
    return !Busy() && InLog(str(S_EXTRACTING_DONE)) > done;
  })) << Log();
  EXPECT_EQ(ReadFile(destination + "/dir/sub/c.txt"), "gamma gamma gamma\n");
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
  OpenArchive();
  WindowRef window = Window();
  HeadlessWindow* main = window.PlatformWindow();
  ASSERT_NE(main, nullptr);
  // the middle of the item at the end of \a path, from the bar, on the screen
  const auto middleOf = [&window](std::vector<std::string> path) {
    gfx::Point middle{-1, -1};
    (void)window.Find("MainMenu").Run([&](BView& view) {
      BMenu* menu = static_cast<BMenu*>(&view);
      for (size_t i = 0; i < path.size() && menu != nullptr; i++) {
        BMenuItem* item =
            path[i].empty() ? menu->ItemAt(0) : menu->FindItem(path[i]);
        if (item == nullptr) {
          return;
        }
        if (i + 1 == path.size()) {
          const gfx::Rect frame = item->Frame();
          middle = menu->ConvertToScreen(
              {(frame.x0 + frame.x1) / 2, (frame.y0 + frame.y1) / 2});
        }
        menu = item->Submenu();
      }
    });
    return middle;
  };
  const auto popups = [this, main]() {
    std::vector<HeadlessWindow*> open;
    for (HeadlessWindow* candidate : fDriver.Platform().Windows()) {
      if (candidate->IsPopup() && candidate->Parent() == main) {
        open.push_back(candidate);
      }
    }
    return open;
  };
  const auto send = [this](HeadlessWindow* to, uint32 what, gfx::Point screen,
                           int32 buttons, bool exited = false) {
    BMessage message(what);
    const gfx::Rect frame = to->Frame();
    (void)message.AddPoint(
        "where", exited ? gfx::Point{-1, -1}
                        : gfx::Point{screen.x - frame.x0, screen.y - frame.y0});
    (void)message.AddInt32("buttons", buttons);
    (void)message.AddInt32("modifiers", 0);
    if (what == kMouseDown) {
      (void)message.AddInt32("clicks", 1);
    }
    if (exited) {
      (void)message.AddBool("be:exited", true);
    }
    EXPECT_TRUE(to->Send(message).has_value());
    (void)fDriver.WaitForIdle();
  };
  const size_t done = InLog(str(S_EXTRACTING_DONE));

  const gfx::Point actions = middleOf({str(S_ACTIONS)});
  send(main, kMouseMoved, actions, 0);
  send(main, kMouseDown, actions, 1);
  send(main, kMouseUp, actions, 0);
  ASSERT_EQ(popups().size(), 1u);
  HeadlessWindow* menu = popups()[0];
  send(menu, kMouseMoved, middleOf({str(S_ACTIONS), str(S_EXTRACT_TO)}), 0);
  ASSERT_EQ(popups().size(), 2u);
  HeadlessWindow* submenu = popups()[1];
  send(menu, kMouseMoved, {}, 0, true);
  const size_t afterLeave = popups().size();
  const gfx::Point folder = middleOf({str(S_ACTIONS), str(S_EXTRACT_TO), ""});
  send(submenu, kMouseMoved, folder, 0);
  send(submenu, kMouseDown, folder, 1);
  send(submenu, kMouseUp, folder, 0);

  EXPECT_EQ(afterLeave, 2u);
  EXPECT_TRUE(popups().empty());
  ASSERT_TRUE(WaitFor([&]() {
    return !Busy() && InLog(str(S_EXTRACTING_DONE)) > done;
  })) << Log();
  EXPECT_EQ(ReadFile(fTemp.Child("a.txt")), "alpha\n");
  EXPECT_EQ(ReadFile(fTemp.Child("dir/sub/c.txt")), "gamma gamma gamma\n");
}

TEST_F(MainWindowTest, TestsTheArchive) {
  // What is tested: The Test command (M_ACTIONS_TEST) of the window.
  // Success criteria: A "Result" alert appears and is confirmed; the log holds
  // the testing and
  //   the testing-done lines.
  // Why it matters: The alert and the log are how the user learns whether the
  // archive is intact;
  //   without them the test's outcome would stay unknown.
  OpenArchive();
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_TEST).has_value());
  ASSERT_TRUE(Answer("Result", str(S_OK)));
  EXPECT_NE(Log().find(str(S_TESTING_ARCHIVE)), std::string::npos);
  EXPECT_NE(Log().find(str(S_TESTING_DONE)), std::string::npos);
}

TEST_F(MainWindowTest, DeletesAfterAsking) {
  // What is tested: Deleting the selected folder dir/sub (M_ACTIONS_DELETE),
  // confirmed in the
  //   warning alert.
  // Success criteria: The list drops to three entries, without dir/sub/c.txt;
  // unzip's listing has
  //   no dir/sub/c.txt but still dir/b.c.
  // Why it matters: Deleting changes the archive on disk: it must happen only
  // after asking,
  //   remove exactly the selection, and the list must show what the archive
  //   then holds.
  OpenArchive();
  Select("dir/sub");
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_DELETE).has_value());
  ASSERT_TRUE(Answer("Warning", str(S_YES_DELETE)));

  ASSERT_TRUE(WaitFor([this]() { return !Busy() && Entries().size() == 3; }));
  const std::vector<std::string> entries = Entries();
  EXPECT_EQ(std::find(entries.begin(), entries.end(), "dir/sub/c.txt"),
            entries.end());
  const std::string listing = ArchiveListing();
  EXPECT_EQ(listing.find("dir/sub/c.txt"), std::string::npos) << listing;
  EXPECT_NE(listing.find("dir/b.c"), std::string::npos) << listing;
}

TEST_F(MainWindowTest, KeepsTheArchiveWhenDeleteIsDeclined) {
  // What is tested: Deleting a.txt, declined in the warning alert.
  // Success criteria: The list keeps its five entries and the archive still
  // holds a.txt. Why it matters: "No" must leave the archive untouched;
  // deleting anyway would destroy data the
  //   user chose to keep.
  OpenArchive();
  Select("a.txt");
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_DELETE).has_value());
  ASSERT_TRUE(Answer("Warning", str(S_NO_DONT_DELETE)));
  ASSERT_TRUE(WaitFor([this]() { return !Busy(); }));
  EXPECT_EQ(Entries().size(), 5u);
  EXPECT_NE(ArchiveListing().find("a.txt"), std::string::npos);
}

TEST_F(MainWindowTest, AddsFilesAtTheTop) {
  // What is tested: Adding a file (M_ADD) with nothing selected.
  // Success criteria: The log reports adding done once more; new.txt is in the
  // list and in the
  //   archive.
  // Why it matters: Adding files is how archives are edited in Beezer; the list
  // and the archive
  //   must agree afterwards.
  OpenArchive();
  const size_t done = InLog(str(S_ADDING_DONE));
  WriteFile(fTemp.Child("new.txt"), "new\n");
  BMessage add(M_ADD);
  (void)add.AddString("paths", fTemp.Child("new.txt"));
  ASSERT_TRUE(fWindow.SendMessage(add).has_value());

  ASSERT_TRUE(WaitFor([this, done]() {
    return !Busy() && InLog(str(S_ADDING_DONE)) > done;
  })) << Log();
  const std::vector<std::string> entries = Entries();
  EXPECT_NE(std::find(entries.begin(), entries.end(), "new.txt"),
            entries.end());
  EXPECT_NE(ArchiveListing().find("new.txt"), std::string::npos);
}

TEST_F(MainWindowTest, AddsFilesIntoTheSelectedFolder) {
  // What is tested: Adding a file (M_ADD) with the folder dir/sub selected.
  // Success criteria: The file is in the list and in the archive as
  // dir/sub/d.txt. Why it matters: Beezer adds into the selected folder, as on
  // Haiku; adding at the top instead
  //   would put the file where the user did not want it.
  OpenArchive();
  const size_t done = InLog(str(S_ADDING_DONE));
  Select("dir/sub");
  WriteFile(fTemp.Child("d.txt"), "delta\n");
  BMessage add(M_ADD);
  (void)add.AddString("paths", fTemp.Child("d.txt"));
  ASSERT_TRUE(fWindow.SendMessage(add).has_value());

  ASSERT_TRUE(WaitFor([this, done]() {
    return !Busy() && InLog(str(S_ADDING_DONE)) > done;
  })) << Log();
  const std::vector<std::string> entries = Entries();
  EXPECT_NE(std::find(entries.begin(), entries.end(), "dir/sub/d.txt"),
            entries.end());
  EXPECT_NE(ArchiveListing().find("dir/sub/d.txt"), std::string::npos);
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
  OpenArchive();
  const size_t done = InLog(str(S_ADDING_DONE));
  ASSERT_EQ(create_directory(fTemp.Child("again").c_str(), 0755), B_OK);
  WriteFile(fTemp.Child("again/a.txt"), "replaced\n");
  BMessage add(M_ADD);
  (void)add.AddString("paths", fTemp.Child("again/a.txt"));
  ASSERT_TRUE(fWindow.SendMessage(add).has_value());

  // skipping the only file adds nothing
  ASSERT_TRUE(Answer("Confirm", str(S_SKIP)));
  ASSERT_TRUE(WaitFor([this]() { return !Busy(); }));
  EXPECT_EQ(InLog(str(S_ADDING_DONE)), done);
  EXPECT_EQ(Shell(fTemp.Path(), "unzip -p archive.zip a.txt"), "alpha\n");

  // replacing it adds it
  ASSERT_TRUE(fWindow.SendMessage(add).has_value());
  ASSERT_TRUE(Answer("Confirm", str(S_REPLACE)));
  ASSERT_TRUE(WaitFor([this, done]() {
    return !Busy() && InLog(str(S_ADDING_DONE)) > done;
  })) << Log();
  EXPECT_EQ(Shell(fTemp.Path(), "unzip -p archive.zip a.txt"), "replaced\n");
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
  ASSERT_TRUE(fPlatform);
  OpenArchive();

  // a file at the top, then a file in a folder: with full paths (the default)
  // its top folder
  const gfx::Point a = RowCenter("a.txt");
  ASSERT_TRUE(fDriver.Drag(Window(), a, {a.x + 900, a.y + 900}).has_value());
  ASSERT_TRUE(WaitFor([this]() { return DraggedFiles().size() == 1; }));
  const gfx::Point c = RowCenter("dir/sub/c.txt");
  ASSERT_TRUE(fDriver.Drag(Window(), c, {c.x + 900, c.y + 900}).has_value());
  ASSERT_TRUE(WaitFor([this]() { return DraggedFiles().size() == 2; }));

  const std::vector<std::vector<std::string>> drags = DraggedFiles();
  ASSERT_EQ(drags[0].size(), 1u);
  EXPECT_EQ(std::filesystem::path(drags[0][0]).filename(), "a.txt");
  EXPECT_EQ(ReadFile(drags[0][0]), "alpha\n");
  ASSERT_EQ(drags[1].size(), 1u);
  EXPECT_EQ(std::filesystem::path(drags[1][0]).filename(), "dir");
  EXPECT_EQ(ReadFile(drags[1][0] + "/sub/c.txt"), "gamma gamma gamma\n");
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
  OpenArchive();
  const size_t done = InLog(str(S_ADDING_DONE));
  WriteFile(fTemp.Child("e.txt"), "epsilon\n");

  // files from the file manager, dropped on the row of dir/sub
  const gfx::Point where = RowCenter("dir/sub");
  auto event = [&](uint32 what, const char* path = nullptr) {
    BMessage message(what);
    (void)message.AddPoint("where", where);
    if (path != nullptr) {
      (void)message.AddString("path", path);
    }
    ASSERT_TRUE(fWindow.SendMessage(message).has_value());
  };
  event(kDropBegin);
  event(kDropPosition);
  event(kDropFile, fTemp.Child("e.txt").c_str());
  event(kDropComplete);
  ASSERT_TRUE(Answer("confirm", str(S_YES_ADD)));

  ASSERT_TRUE(WaitFor([this, done]() {
    return !Busy() && InLog(str(S_ADDING_DONE)) > done;
  })) << Log();
  const std::vector<std::string> entries = Entries();
  EXPECT_NE(std::find(entries.begin(), entries.end(), "dir/sub/e.txt"),
            entries.end());
  EXPECT_NE(ArchiveListing().find("dir/sub/e.txt"), std::string::npos);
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
  Shell(fTemp.Path(), "echo 'the old comment' | zip -qz archive.zip");
  Open(fArchive);

  // a comment shows when the archive opens
  WindowRef comment;
  ASSERT_TRUE(WaitFor([&]() {
    comment = fDriver.Window(str(S_COMMENT_WINDOW_TITLE));
    return comment.IsValid();
  }));
  ViewRef text = comment.Find("CommentWindow:TextView");
  EXPECT_NE(text.With<BTextView>(
                    [](BTextView& view) { return std::string(view.Text()); })
                .value_or(std::string())
                .find("the old comment"),
            std::string::npos);
  EXPECT_EQ(comment.Find("CommentWindow:FileNameView").Text(), "archive.zip");

  // saving writes it into the archive
  (void)text.With<BTextView>([](BTextView& view) {
    view.SetText("the new comment");
    return true;
  });
  ASSERT_TRUE(fDriver.Click(comment.FindByLabel(str(S_COMMENT_WINDOW_SAVE)))
                  .has_value());
  ASSERT_TRUE(WaitFor([this]() {
    return Shell(fTemp.Path(), "unzip -z archive.zip")
               .find("the new comment") != std::string::npos;
  })) << Shell(fTemp.Path(), "unzip -z archive.zip");
  EXPECT_TRUE(beezer_test::WaitUntilClosed(comment));
}

TEST_F(MainWindowTest, ShowsTheArchiveInformation) {
  // What is tested: The archive information window (M_FILE_ARCHIVE_INFO).
  // Success criteria: It shows the file name archive.zip, 3 files, 2 folders, 5
  // entries in total,
  //   a type starting with "zip", the archive's folder as path and an original
  //   size with "31" (the bytes of the three files); it closes on request.
  // Why it matters: The information window is where the user checks an
  // archive's size and
  //   content; wrong counts or sizes would misinform them.
  OpenArchive();
  ASSERT_TRUE(fWindow.SendMessage(M_FILE_ARCHIVE_INFO).has_value());
  WindowRef info;
  ASSERT_TRUE(WaitFor([&]() {
    info = fDriver.Window(str(S_ARK_INFO_WINDOW_TITLE));
    return info.IsValid();
  }));
  EXPECT_EQ(info.Find("ArkInfoWindow:FileNameView").Text(), "archive.zip");
  EXPECT_EQ(info.Find("ArkInfoWindow:FileCountStr").Text(), "3");
  EXPECT_EQ(info.Find("ArkInfoWindow:FolderCountStr").Text(), "2");
  EXPECT_EQ(info.Find("ArkInfoWindow:TotalCountStr").Text(), "5");
  EXPECT_EQ(info.Find("ArkInfoWindow:TypeStr").Text().rfind("zip", 0), 0u);
  EXPECT_EQ(info.Find("ArkInfoWindow:PathStr").Text(), fTemp.Path());
  EXPECT_NE(info.Find("ArkInfoWindow:OriginalSizeStr").Text().find("31"),
            std::string::npos);
  ASSERT_TRUE(info.PlatformWindow()->RequestClose().has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(info));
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
  OpenArchive();
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_SEARCH_ARCHIVE).has_value());
  WindowRef search;
  ASSERT_TRUE(WaitFor([&]() {
    search = fDriver.Window(str(S_SEARCH_WINDOW_TITLE));
    return search.IsValid();
  }));
  EXPECT_EQ(search.Find("SearchWindow:FileNameView").Text(), "archive.zip");
  EXPECT_FALSE(search.Find("SearchWindow:SearchBtn").IsEnabled())
      << "nothing to search for yet";

  // "txt" contained in the names of all entries (the default match is
  // "contains")
  ASSERT_TRUE(fDriver.Type(search.Find("SearchWindow:SearchTextControl"), "txt")
                  .has_value());
  ASSERT_TRUE(
      fDriver.Click(search.Find("SearchWindow:AllEntriesOpt")).has_value());
  ASSERT_TRUE(fDriver.Click(search.Find("SearchWindow:SearchBtn")).has_value());

  // the window closes (it is not persistent) and the entries are selected
  EXPECT_TRUE(beezer_test::WaitUntilClosed(search));
  EXPECT_TRUE(WaitFor([this]() { return Selected() == "dir/sub/c.txt,a.txt"; }))
      << Selected();
  EXPECT_NE(Log().find(str(S_SEARCHING_DONE)), std::string::npos);

  // the next search window has the settings of the last
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_SEARCH_ARCHIVE).has_value());
  ASSERT_TRUE(WaitFor([&]() {
    search = fDriver.Window(str(S_SEARCH_WINDOW_TITLE));
    return search.IsValid();
  }));
  EXPECT_EQ(search.Find("SearchWindow:SearchTextControl")
                .With<BTextControl>([](BTextControl& control) {
                  return std::string(control.Text());
                })
                .value_or("?"),
            "txt");
  ASSERT_TRUE(search.PlatformWindow()->RequestClose().has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(search));
}

TEST_F(MainWindowTest, SearchesByEachKindOfExpression) {
  // What is tested: M_SEARCH with each kind of expression (starts with, ends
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
  OpenArchive();
  auto search = [this](int32 type, const char* expression, bool invert = false,
                       bool inSelection = false, bool deselect = false) {
    BMessage message(M_SEARCH);
    (void)message.AddInt32(kExprType, type);
    (void)message.AddString(kExpr, expression);
    (void)message.AddInt32(kSearchField, kNameField);
    (void)message.AddBool(kIgnoreCase, true);
    (void)message.AddBool(kInvertSelection, invert);
    (void)message.AddBool(kAddToSelection, deselect);
    (void)message.AddBool(kSearchSelection, inSelection);
    (void)message.AddBool(kAllFiles, true);
    EXPECT_TRUE(fWindow.SendMessage(message).has_value());
    (void)fDriver.WaitForIdle();
    return Selected();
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
  ASSERT_TRUE(Answer("Error", str(S_OK)));
}

TEST_F(MainWindowTest, CreatesAFolderInTheArchive) {
  // What is tested: Creating a folder (M_ACTIONS_CREATE_FOLDER) in the selected
  // folder dir/sub,
  //   its name typed into the input alert; then a folder named like one that
  //   exists in dir.
  // Success criteria: The alert's title names dir/sub; after Create the list
  // has dir/sub/new and
  //   unzip shows dir/sub/new/; creating "sub" in dir ends in an error alert.
  // Why it matters: The new folder must land in the selected folder of the
  // archive file itself,
  //   and a duplicate must be refused instead of making two entries with one
  //   path.
  OpenArchive();
  auto askForName = [this]() {
    WindowRef ask;
    EXPECT_TRUE(WaitFor([&]() {
      for (WindowRef window : fDriver.Windows()) {
        if (window.Find("InputAlert:Input").IsValid()) {
          ask = window;
        }
      }
      return ask.IsValid();
    }));
    return ask;
  };

  // a new folder in dir/sub
  Select("dir/sub");
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_CREATE_FOLDER).has_value());
  WindowRef ask = askForName();
  ASSERT_TRUE(ask.IsValid());
  EXPECT_NE(ask.Title().find("dir/sub"), std::string::npos) << ask.Title();
  ASSERT_TRUE(fDriver.Type(ask.Find("InputAlert:Input"), "new").has_value());
  ASSERT_TRUE(fDriver.Click(ask.FindByLabel(str(S_CREATE))).has_value());
  ASSERT_TRUE(WaitFor([this]() {
    const std::vector<std::string> entries = Entries();
    return std::find(entries.begin(), entries.end(), "dir/sub/new") !=
           entries.end();
  }));
  EXPECT_NE(ArchiveListing().find("dir/sub/new/"), std::string::npos)
      << ArchiveListing();

  // a folder that is there already is refused
  Select("dir");
  ASSERT_TRUE(fWindow.SendMessage(M_ACTIONS_CREATE_FOLDER).has_value());
  ask = askForName();
  ASSERT_TRUE(fDriver.Type(ask.Find("InputAlert:Input"), "sub").has_value());
  ASSERT_TRUE(fDriver.Click(ask.FindByLabel(str(S_CREATE))).has_value());
  ASSERT_TRUE(Answer("Error", str(S_OK)));
}

TEST_F(MainWindowTest, TogglesTheBarsAndTheLog) {
  // What is tested: Hiding and showing the tool bar (M_TOGGLE_TOOLBAR) and the
  // log
  //   (M_TOGGLE_LOG).
  // Success criteria: Hiding the tool bar shrinks it below half its height;
  // hiding the log grows
  //   the list by more than 100 pixels; showing both again restores the tool
  //   bar's height.
  // Why it matters: The port lays the window out with NewGUI; if hiding did not
  // give the room to
  //   the list or showing did not restore the bar, the window would keep gaps
  //   or a cut-off tool bar.
  OpenArchive();
  const std::optional<gfx::Rect> toolBarFrame =
      Window().Find("MainWindow:ToolBar").Frame();
  const std::optional<gfx::Rect> listFrame = List().Frame();
  ASSERT_TRUE(toolBarFrame.has_value());
  ASSERT_TRUE(listFrame.has_value());
  // Both asserted above
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
  const float toolBarHeight = toolBarFrame->Height();
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
  const float listHeight = listFrame->Height();

  ASSERT_TRUE(fWindow.SendMessage(M_TOGGLE_TOOLBAR).has_value());
  ASSERT_TRUE(WaitFor([&]() {
    return Window().Find("MainWindow:ToolBar").Frame()->Height() <
           toolBarHeight / 2;
  }));

  ASSERT_TRUE(fWindow.SendMessage(M_TOGGLE_LOG).has_value());
  ASSERT_TRUE(
      WaitFor([&]() { return List().Frame()->Height() > listHeight + 100; }));

  ASSERT_TRUE(fWindow.SendMessage(M_TOGGLE_TOOLBAR).has_value());
  ASSERT_TRUE(fWindow.SendMessage(M_TOGGLE_LOG).has_value());
  ASSERT_TRUE(WaitFor([&]() {
    return Window().Find("MainWindow:ToolBar").Frame()->Height() ==
           toolBarHeight;
  }));
}

TEST_F(MainWindowTest, ClosesForAFileItCannotOpen) {
  // What is tested: Opening notes.xyz, a file that is no archive.
  // Success criteria: An error alert appears, the window closes and the
  // application receives
  //   M_UNREG_WINDOW.
  // Why it matters: An unknown file must not leave an empty window behind, and
  // the application
  //   must hear that the window is gone (M_UNREG_WINDOW), since that is how it
  //   knows when to quit.
  WriteFile(fTemp.Child("notes.xyz"), "not an archive\n");
  Open(fTemp.Child("notes.xyz"));

  // the alert says so, the window closes and tells the application
  WindowRef alert;
  ASSERT_TRUE(WaitFor([&]() {
    alert = fDriver.Window("error");
    return alert.IsValid();
  }));
  ASSERT_TRUE(WaitFor([this]() { return !fWindow.IsValid(); }));
  EXPECT_TRUE(WaitFor([this]() {
    const std::vector<uint32> commands = fApp.Commands();
    return std::find(commands.begin(), commands.end(), M_UNREG_WINDOW) !=
           commands.end();
  }));
  ASSERT_TRUE(fDriver.Click(alert.FindByLabel(str(S_OK))).has_value());
}

}  // namespace
