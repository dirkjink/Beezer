/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// What Beezer keeps between runs: its preferences (one file each, a flattened
// message), the recently used archives and folders, and the rules that tell an
// archive's type by its name.

#include <beezer/preferences.hpp>

#include <beezer/prefs_fields.hpp>
#include <beezer/private/temp_directory.hpp>
#include <beezer/recent_mgr.hpp>
#include <beezer/rule_mgr.hpp>
#include <beezer/ui_constants.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Path.h>
#include <gtest/gtest.h>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>

#include <fstream>
#include <memory>
#include <string>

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
  TempDirectory temp;
  {
    Preferences prefs(temp.Child("settings").c_str(), "misc_settings");
    (void)prefs.SetBool("flag", true);
    (void)prefs.SetInt8("startup", 2);
    (void)prefs.SetRect("frame", gfx::Rect{10, 20, 330, 420});
    prefs.SetColor("color", K_ACTIVE_SELECT_COLOR);
    // written when it goes, into a folder made for it
  }

  Preferences prefs(temp.Child("settings").c_str(), "misc_settings");
  EXPECT_STREQ(prefs.Location(), temp.Child("settings/misc_settings").c_str());
  EXPECT_TRUE(prefs.FindBoolDef("flag", false));
  EXPECT_EQ(prefs.FindInt8Def("startup", 0), 2);
  EXPECT_EQ(prefs.FindInt8Def("missing", 7), 7);
  EXPECT_EQ(prefs.GetRect("frame", {}), (gfx::Rect{10, 20, 330, 420}));
  EXPECT_EQ(prefs.FindColorDef("color", K_BLACK_COLOR), K_ACTIVE_SELECT_COLOR);
  EXPECT_EQ(prefs.FindColorDef("missing", K_BLACK_COLOR), K_BLACK_COLOR);
}

TEST(Preferences, IgnoresBrokenFiles) {
  // What is tested: Preferences reading a file that is not a flattened message.
  // Success criteria: The preferences are empty.
  // Why it matters: A damaged or foreign settings file must not crash Beezer at
  // start; it falls
  //   back to its defaults instead.
  TempDirectory temp;
  std::ofstream(temp.Child("broken")) << "not a flattened message";
  Preferences prefs(temp.Path().c_str(), "broken");
  EXPECT_TRUE(prefs.IsEmpty());
}

TEST(Preferences, CloseWritesAndLetsGoOfTheFile) {
  // What is tested: Close() on preferences with a value, then another value set
  // and the
  //   preferences destroyed.
  // Success criteria: After Close() the file has the first value and Location()
  // is null; the
  //   value set afterwards is not written, the file still has only the first.
  // Why it matters: Beezer closes its global preferences when the application
  // goes
  //   (Beezer::~Beezer()), so that their destructors, which run after main()
  //   returns, no longer write through the storage kit, whose statics may be
  //   gone by then. Writing there used freed memory and crashed or hung Beezer
  //   as it ended.
  TempDirectory temp;
  {
    Preferences prefs(temp.Path().c_str(), "misc_settings");
    (void)prefs.SetInt8("startup", 2);
    prefs.Close();
    EXPECT_EQ(prefs.Location(), nullptr);

    Preferences written(temp.Path().c_str(), "misc_settings");
    EXPECT_EQ(written.FindInt8Def("startup", 0), 2);
    written.SetLocation("");

    (void)prefs.SetInt8("later", 3);
  }

  Preferences prefs(temp.Path().c_str(), "misc_settings");
  EXPECT_EQ(prefs.FindInt8Def("startup", 0), 2);
  EXPECT_EQ(prefs.FindInt8Def("later", 0), 0);
}

TEST(RecentMgr, KeepsTheNewestFirstOnce) {
  // What is tested: RecentMgr for files (at most 2, saved in preferences and
  // loaded again) and
  //   for extraction folders, and the menus they build.
  // Success criteria: The file menu has c.zip then a.zip (a.zip once, b.zip
  // removed, the missing
  //   gone.zip left out), each with M_RECENT_ITEM and its path under "refs";
  //   the folder menu offers the not yet existing folder, not the file a.zip,
  //   with M_RECENT_EXTRACT_ITEM.
  // Why it matters: The recent menus let the user reopen archives and extract
  // to the usual
  //   folders; duplicates, vanished files or the wrong command would make them
  //   useless or open the wrong thing.
  TempDirectory temp;
  for (const char* name : {"a.zip", "b.zip", "c.zip"}) {
    std::ofstream(temp.Child(name)) << "x";
  }

  Preferences prefs(temp.Path().c_str(), "recent");
  {
    RecentMgr recent(2, &prefs, ritFile, false);
    recent.AddPath(temp.Child("a.zip").c_str());
    recent.AddPath(temp.Child("b.zip").c_str());
    recent.AddPath(temp.Child("a.zip").c_str());
    recent.AddPath(temp.Child("c.zip").c_str());
    recent.AddPath(temp.Child("gone.zip").c_str());
    recent.RemovePath(temp.Child("b.zip").c_str());
  }

  // saved and loaded again; a file that is gone is not offered, at most two are
  RecentMgr recent(2, &prefs, ritFile, false);
  std::unique_ptr<BMenu> menu = recent.BuildMenu("Open", "refs", BMessenger());
  ASSERT_EQ(menu->CountItems(), 2);
  EXPECT_EQ(menu->ItemAt(0)->Label(), "c.zip");
  EXPECT_EQ(menu->ItemAt(1)->Label(), "a.zip");
  ASSERT_NE(menu->ItemAt(0)->Message(), nullptr);
  EXPECT_EQ(menu->ItemAt(0)->Message()->what, (uint32)M_RECENT_ITEM);
  EXPECT_EQ(menu->ItemAt(0)->Message()->GetString("refs", ""),
            temp.Child("c.zip"));

  // folders that do not exist (yet) are offered as extraction targets
  RecentMgr folders(5, nullptr, ritFolder, true);
  folders.SetCommand(M_RECENT_EXTRACT_ITEM);
  folders.AddPath(temp.Child("not yet").c_str());
  folders.AddPath(temp.Child("a.zip").c_str());
  std::unique_ptr<BMenu> extract =
      folders.BuildMenu("Extract to", kPath, BMessenger());
  ASSERT_EQ(extract->CountItems(), 1);
  EXPECT_EQ(extract->ItemAt(0)->Label(), temp.Child("not yet"));
  EXPECT_EQ(extract->ItemAt(0)->Message()->what, (uint32)M_RECENT_EXTRACT_ITEM);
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
  TempDirectory temp;
  BDirectory directory(temp.Path().c_str());
  RuleMgr rules(&directory, "_bzr_rules.txt");
  EXPECT_TRUE(BEntry(temp.Child("_bzr_rules.txt").c_str()).Exists())
      << "the default rules are written";

  auto typeOf = [&](const char* name) {
    BPath path("/tmp", name);
    std::unique_ptr<char[]> type(rules.ValidateFileType(&path));
    return type ? std::string(type.get()) : std::string("<none>");
  };
  EXPECT_EQ(typeOf("archive.zip"), "application/zip");
  EXPECT_EQ(typeOf("archive.ZIP"), "application/zip");
  EXPECT_EQ(typeOf("archive.tar.gz"), "application/x-gzip");
  EXPECT_EQ(typeOf("archive.tgz"), "application/x-gzip");
  EXPECT_EQ(typeOf("archive.tar.bz2"), "application/x-bzip2");
  EXPECT_EQ(typeOf("archive.7z"), "application/x-7zip-compressed");
  EXPECT_EQ(typeOf("archive.rar"), "application/x-rar-compressed");
  // not an archive: the type NewGUI guesses
  EXPECT_EQ(typeOf("notes.txt"), "text/plain");
}

}  // namespace
