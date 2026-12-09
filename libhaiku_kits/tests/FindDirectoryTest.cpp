/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// find_directory() on Linux: the XDG directories.

#include <FindDirectory.h>
#include <Path.h>

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

#include "TempDirectory.hpp"


namespace {


// Sets an environment variable for the lifetime of the object.
class ScopedEnvironment {
public:
	ScopedEnvironment(const char* name, const std::string& value)
		:
		fName(name)
	{
		if (const char* old = getenv(name))
			fOld = old;
		setenv(name, value.c_str(), 1);
	}

	~ScopedEnvironment()
	{
		if (fOld)
			setenv(fName, fOld->c_str(), 1);
		else
			unsetenv(fName);
	}

private:
	const char* fName;
	std::optional<std::string> fOld;
};


std::string
Find(directory_which which, bool create = false)
{
	BPath path;
	if (find_directory(which, &path, create) != B_OK)
		return "<error>";
	return path.Path();
}


TEST(FindDirectory, FollowsXdgVariables)
{
	// What is tested: find_directory() of the Linux port with HOME and XDG_CONFIG_HOME,
	//   XDG_DATA_HOME and XDG_CACHE_HOME pointing into a temporary directory.
	// Success criteria: B_USER_DIRECTORY is HOME; the settings, data and cache directories are the
	//   XDG folders (created on request); the trash is <data>/Trash/files.
	// Why it matters: Beezer's preferences, rules and recent lists live in the settings directory;
	//   a port that ignored the XDG variables would keep them where the user's desktop does not
	//   look, and its trash would not be the desktop's trash.
	TempDirectory temp;
	ScopedEnvironment home("HOME", temp.Path());
	ScopedEnvironment config("XDG_CONFIG_HOME", temp.Child("config"));
	ScopedEnvironment data("XDG_DATA_HOME", temp.Child("data"));
	ScopedEnvironment cache("XDG_CACHE_HOME", temp.Child("cache"));

	EXPECT_EQ(Find(B_USER_DIRECTORY), temp.Path());
	EXPECT_EQ(Find(B_USER_SETTINGS_DIRECTORY, true), temp.Child("config"));
	EXPECT_EQ(Find(B_USER_DATA_DIRECTORY, true), temp.Child("data"));
	EXPECT_EQ(Find(B_USER_CACHE_DIRECTORY, true), temp.Child("cache"));
	EXPECT_EQ(Find(B_TRASH_DIRECTORY, true), temp.Child("data/Trash/files"));
}


TEST(FindDirectory, FallsBackBelowHome)
{
	// What is tested: find_directory() with a relative XDG_CONFIG_HOME and no XDG_DATA_HOME.
	// Success criteria: The relative value is ignored, as the XDG specification says: settings are
	//   $HOME/.config, data $HOME/.local/share, and the desktop $HOME/Desktop.
	// Why it matters: Most systems set none of the variables, and Beezer must still find its
	//   settings at the usual place; a relative value must not make it write below whatever the
	//   current directory is.
	TempDirectory temp;
	ScopedEnvironment home("HOME", temp.Path());
	// relative values are to be ignored, says the specification
	ScopedEnvironment config("XDG_CONFIG_HOME", "relative");
	unsetenv("XDG_DATA_HOME");

	EXPECT_EQ(Find(B_USER_SETTINGS_DIRECTORY), temp.Child(".config"));
	EXPECT_EQ(Find(B_USER_DATA_DIRECTORY), temp.Child(".local/share"));
	EXPECT_EQ(Find(B_DESKTOP_DIRECTORY), temp.Child("Desktop"));
}


TEST(FindDirectory, ReadsTheLocalizedDesktop)
{
	// What is tested: B_DESKTOP_DIRECTORY with a user-dirs.dirs in the config directory, as
	//   xdg-user-dirs-update writes it, naming "$HOME/Schreibtisch" as the desktop.
	// Success criteria: The desktop directory is $HOME/Schreibtisch, with $HOME expanded.
	// Why it matters: On a localized desktop (here German) the desktop folder is not "Desktop";
	//   Beezer would use a folder the user's file manager does not show as the desktop.
	TempDirectory temp;
	ScopedEnvironment home("HOME", temp.Path());
	ScopedEnvironment config("XDG_CONFIG_HOME", temp.Child("config"));
	ASSERT_EQ(Find(B_USER_SETTINGS_DIRECTORY, true), temp.Child("config"));
	FILE* dirs = fopen(temp.Child("config/user-dirs.dirs").c_str(), "w");
	ASSERT_NE(dirs, nullptr);
	fputs("# written by xdg-user-dirs-update\n"
		"XDG_DESKTOP_DIR=\"$HOME/Schreibtisch\"\n"
		"XDG_DOWNLOAD_DIR=\"$HOME/Downloads\"\n", dirs);
	fclose(dirs);

	EXPECT_EQ(Find(B_DESKTOP_DIRECTORY), temp.Child("Schreibtisch"));
}


TEST(FindDirectory, TemporaryAndUnknown)
{
	// What is tested: B_SYSTEM_TEMP_DIRECTORY with TMPDIR set, and the C find_directory() for a
	//   directory the port does not map (B_SYSTEM_FONTS_DIRECTORY).
	// Success criteria: The temporary directory is TMPDIR's /var/tmp; the unmapped directory gives
	//   B_BAD_VALUE.
	// Why it matters: The archivers work in the temporary directory (listing archives, extracting
	//   files to view) and must honour the user's TMPDIR; a Haiku directory without a Linux
	//   counterpart must fail instead of returning a made-up path Beezer would write into.
	ScopedEnvironment tmp("TMPDIR", "/var/tmp");
	EXPECT_EQ(Find(B_SYSTEM_TEMP_DIRECTORY), "/var/tmp");

	char buffer[B_PATH_NAME_LENGTH];
	EXPECT_EQ(find_directory(B_SYSTEM_FONTS_DIRECTORY, static_cast<dev_t>(-1), false, buffer, sizeof(buffer)),
		B_BAD_VALUE);
}


} // namespace
