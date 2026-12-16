/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// What Beezer keeps between runs: its preferences (one file each, a flattened
// message), the recently used archives and folders, and the rules that tell an
// archive's type by its name.

#include <beezer/preferences.hpp>

#include <beezer/private/temp_directory.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/rule_mgr.hpp>
#include <beezer/ui_constants.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Path.h>
#include <String.h>
#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/message.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>

#include <fstream>
#include <memory>
#include <string>

namespace beezer_app {

namespace {

using namespace ngui;

TEST(Preferences, WritesAndReadsAgain) {
  // What is tested: Preferences written when the object goes (into a settings
  // folder it makes)
  //   and read again: a bool, an int8, a rectangle and a color.
  // Success criteria: The file is settings/misc_settings; every value reads
  // back as written, and
  //   missing keys give the defaults passed.
  // Why it matters: Beezer keeps its settings as one flattened message per
  // file; a lost value or
  //   ignored default would reset the user's settings at every start.
  const details::TempDirectory temp;
  {
    Preferences prefs(temp.child("settings").c_str(), "misc_settings");
    (void)prefs.set_bool("flag", true);
    (void)prefs.set_int8("startup", 2);
    (void)prefs.set_rect("frame", gfx::Rect{10, 20, 330, 420});
    prefs.set_color("color", active_select_color);
    // written when it goes, into a folder made for it
  }

  const Preferences prefs(temp.child("settings").c_str(), "misc_settings");
  EXPECT_STREQ(prefs.location(), temp.child("settings/misc_settings").c_str());
  EXPECT_TRUE(prefs.find_bool_def("flag", false));
  EXPECT_EQ(prefs.find_int8_def("startup", 0), 2);
  EXPECT_EQ(prefs.find_int8_def("missing", 7), 7);
  EXPECT_EQ(prefs.get_rect("frame", {}), (gfx::Rect{10, 20, 330, 420}));
  EXPECT_EQ(prefs.find_color_def("color", black_color), active_select_color);
  EXPECT_EQ(prefs.find_color_def("missing", black_color), black_color);
}

TEST(Preferences, IgnoresBrokenFiles) {
  // What is tested: Preferences reading a file that is not a flattened message.
  // Success criteria: The preferences are empty.
  // Why it matters: A damaged or foreign settings file must not crash Beezer at
  // start; it falls
  //   back to its defaults instead.
  const details::TempDirectory temp;
  std::ofstream(temp.child("broken")) << "not a flattened message";
  const Preferences prefs(temp.path().c_str(), "broken");
  EXPECT_TRUE(prefs.is_empty());
}

TEST(Preferences, CloseWritesAndLetsGoOfTheFile) {
  // What is tested: Close() on preferences with a value, then another value set
  // and the
  //   preferences destroyed.
  // Success criteria: After Close() the file has the first value and location()
  // is null; the
  //   value set afterwards is not written, the file still has only the first.
  // Why it matters: Beezer closes its global preferences when the application
  // goes
  //   (Beezer::~Beezer()), so that their destructors, which run after main()
  //   returns, no longer write through the storage kit, whose statics may be
  //   gone by then. Writing there used freed memory and crashed or hung Beezer
  //   as it ended.
  const details::TempDirectory temp;
  {
    Preferences prefs(temp.path().c_str(), "misc_settings");
    (void)prefs.set_int8("startup", 2);
    prefs.close();
    EXPECT_EQ(prefs.location(), nullptr);

    Preferences written(temp.path().c_str(), "misc_settings");
    EXPECT_EQ(written.find_int8_def("startup", 0), 2);
    written.set_location("");

    (void)prefs.set_int8("later", 3);
  }

  const Preferences prefs(temp.path().c_str(), "misc_settings");
  EXPECT_EQ(prefs.find_int8_def("startup", 0), 2);
  EXPECT_EQ(prefs.find_int8_def("later", 0), 0);
}

TEST(RecentMgr, KeepsTheNewestFirstOnce) {
  // What is tested: RecentMgr for files (at most 2, saved in preferences and
  // loaded again) and
  //   for extraction folders, and the menus they build.
  // Success criteria: The file menu has c.zip then a.zip (a.zip once, b.zip
  // removed, the missing
  //   gone.zip left out), each with msg_recent_item and its path under "refs";
  //   the folder menu offers the not yet existing folder, not the file a.zip,
  //   with msg_recent_extract_item.
  // Why it matters: The recent menus let the user reopen archives and extract
  // to the usual
  //   folders; duplicates, vanished files or the wrong command would make them
  //   useless or open the wrong thing.
  const details::TempDirectory temp;
  for (const char* name : {"a.zip", "b.zip", "c.zip"}) {
    std::ofstream(temp.child(name)) << "x";
  }

  Preferences prefs(temp.path().c_str(), "recent");
  {
    RecentMgr recent(2, &prefs, rit_file, false);
    recent.add_path(temp.child("a.zip").c_str());
    recent.add_path(temp.child("b.zip").c_str());
    recent.add_path(temp.child("a.zip").c_str());
    recent.add_path(temp.child("c.zip").c_str());
    recent.add_path(temp.child("gone.zip").c_str());
    recent.remove_path(temp.child("b.zip").c_str());
  }

  // saved and loaded again; a file that is gone is not offered, at most two are
  RecentMgr recent(2, &prefs, rit_file, false);
  std::unique_ptr<widgets::Menu> menu =
      recent.build_menu("Open", "refs", Messenger());
  ASSERT_EQ(menu->count_items(), 2);
  EXPECT_EQ(menu->item_at(0)->label(), "c.zip");
  EXPECT_EQ(menu->item_at(1)->label(), "a.zip");
  ASSERT_NE(menu->item_at(0)->message(), nullptr);
  EXPECT_EQ(menu->item_at(0)->message()->what, (uint32)msg_recent_item);
  EXPECT_EQ(menu->item_at(0)->message()->get_string("refs", ""),
            temp.child("c.zip"));

  // folders that do not exist (yet) are offered as extraction targets
  RecentMgr folders(5, nullptr, rit_folder, true);
  folders.set_command(msg_recent_extract_item);
  folders.add_path(temp.child("not yet").c_str());
  folders.add_path(temp.child("a.zip").c_str());
  std::unique_ptr<widgets::Menu> extract =
      folders.build_menu("Extract to", path_field, Messenger());
  ASSERT_EQ(extract->count_items(), 1);
  EXPECT_EQ(extract->item_at(0)->label(), temp.child("not yet"));
  EXPECT_EQ(extract->item_at(0)->message()->what,
            (uint32)msg_recent_extract_item);
}

TEST(RuleMgr, TellsTheTypeByTheName) {
  // What is tested: RuleMgr with its default rules file, telling an archive's
  // MIME type by its
  //   name.
  // Success criteria: The rules file is written; zip in either case, tar.gz,
  // tgz, tar.bz2, 7z and
  //   rar give their archive types; notes.txt gives text/plain, the type NewGUI
  //   guesses.
  // Why it matters: On Linux files carry no type attribute as on Haiku's BFS,
  // so Beezer knows an
  //   archive by its name; a wrong rule would open it with the wrong archiver
  //   or not at all.
  const details::TempDirectory temp;
  BDirectory directory(temp.path().c_str());
  RuleMgr rules(&directory, "_bzr_rules.txt");
  EXPECT_TRUE(BEntry(temp.child("_bzr_rules.txt").c_str()).Exists())
      << "the default rules are written";

  auto type_of = [&](const char* name) {
    BPath path("/tmp", name);
    const BString type = rules.validate_file_type(&path);
    return type.IsEmpty() ? std::string("<none>") : std::string(type.String());
  };
  EXPECT_EQ(type_of("archive.zip"), "application/zip");
  EXPECT_EQ(type_of("archive.ZIP"), "application/zip");
  EXPECT_EQ(type_of("archive.tar.gz"), "application/x-gzip");
  EXPECT_EQ(type_of("archive.tgz"), "application/x-gzip");
  EXPECT_EQ(type_of("archive.tar.bz2"), "application/x-bzip2");
  EXPECT_EQ(type_of("archive.7z"), "application/x-7zip-compressed");
  EXPECT_EQ(type_of("archive.rar"), "application/x-rar-compressed");
  // not an archive: the type NewGUI guesses
  EXPECT_EQ(type_of("notes.txt"), "text/plain");
}

}  // namespace

}  // namespace beezer_app
