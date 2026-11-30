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

#include "TempDirectory.h"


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
	ScopedEnvironment tmp("TMPDIR", "/var/tmp");
	EXPECT_EQ(Find(B_SYSTEM_TEMP_DIRECTORY), "/var/tmp");

	char buffer[B_PATH_NAME_LENGTH];
	EXPECT_EQ(find_directory(B_SYSTEM_FONTS_DIRECTORY, -1, false, buffer, sizeof(buffer)),
		B_BAD_VALUE);
}


} // namespace
