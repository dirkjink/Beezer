/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// What Beezer keeps between runs: its preferences (one file each, a flattened message), the
// recently used archives and folders, and the rules that tell an archive's type by its name.

#include <Directory.h>
#include <Entry.h>
#include <Path.h>

#include <ngui/Menu.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>

#include <gtest/gtest.h>

#include <fstream>
#include <memory>
#include <string>

#include "MsgConstants.h"
#include "Preferences.h"
#include "PrefsFields.h"
#include "RecentMgr.h"
#include "RuleMgr.h"
#include "Shared.h"
#include "UIConstants.h"
#include "../HaikuKits/TempDirectory.h"


namespace {


using namespace ngui;


TEST(Preferences, WritesAndReadsAgain)
{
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


TEST(Preferences, IgnoresBrokenFiles)
{
	TempDirectory temp;
	std::ofstream(temp.Child("broken")) << "not a flattened message";
	Preferences prefs(temp.Path().c_str(), "broken");
	EXPECT_TRUE(prefs.IsEmpty());
}


TEST(RecentMgr, KeepsTheNewestFirstOnce)
{
	TempDirectory temp;
	for (const char* name : {"a.zip", "b.zip", "c.zip"})
		std::ofstream(temp.Child(name)) << "x";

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
	EXPECT_EQ(menu->ItemAt(0)->Message()->GetString("refs", ""), temp.Child("c.zip"));

	// folders that do not exist (yet) are offered as extraction targets
	RecentMgr folders(5, nullptr, ritFolder, true);
	folders.SetCommand(M_RECENT_EXTRACT_ITEM);
	folders.AddPath(temp.Child("not yet").c_str());
	folders.AddPath(temp.Child("a.zip").c_str());
	std::unique_ptr<BMenu> extract = folders.BuildMenu("Extract to", kPath, BMessenger());
	ASSERT_EQ(extract->CountItems(), 1);
	EXPECT_EQ(extract->ItemAt(0)->Label(), temp.Child("not yet"));
	EXPECT_EQ(extract->ItemAt(0)->Message()->what, (uint32)M_RECENT_EXTRACT_ITEM);
}


TEST(RuleMgr, TellsTheTypeByTheName)
{
	TempDirectory temp;
	BDirectory directory(temp.Path().c_str());
	RuleMgr rules(&directory, "_bzr_rules.txt");
	EXPECT_TRUE(BEntry(temp.Child("_bzr_rules.txt").c_str()).Exists()) << "the default rules are written";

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


} // namespace
