/*
 * Copyright 2004, François Revol.
 * Copyright 2007-2010, Axel Dörfler, axeld@pinc-software.de.
 * Copyright 2011, Oliver Tappe <zooey@hirschkaefer.de>
 * Copyright 2011, Ingo Weinhold, ingo_weinhold@gmx.de.
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

/*!	find_directory() for Linux, after Haiku's version for its build tools
	(src/build/libroot/find_directory.cpp). That one places every directory
	below the generated directory of Haiku's build; this one maps the
	directories an application asks for to their places on a Linux desktop,
	after the XDG Base Directory Specification and xdg-user-dirs:

	- user settings: $XDG_CONFIG_HOME, else ~/.config
	- user data: $XDG_DATA_HOME, else ~/.local/share
	- user cache: $XDG_CACHE_HOME, else ~/.cache
	- desktop: XDG_DESKTOP_DIR from $XDG_CONFIG_HOME/user-dirs.dirs (the
	  name is localized there), else ~/Desktop
	- trash: the files directory of the home trash, $XDG_DATA_HOME/Trash/files
	  (only the directory: the trash specification also wants an entry in
	  Trash/info for each file, which find_directory() cannot know of)
	- temporary files: $TMPDIR, else /tmp

	The others are the user's home, the system's settings (/etc), cache
	(/var/cache) and binaries (/usr/bin, ~/.local/bin). Anything else gives
	B_BAD_VALUE, as in Haiku's build version.
*/


#include <FindDirectory.h>

#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#include <StorageDefs.h>

#include <find_directory_private.h>


/*! make dir and its parents if needed */
static int
create_path(const char *path, mode_t mode)
{
	char buffer[B_PATH_NAME_LENGTH + 1];
	int pathLength;
	int i = 0;

	if (path == NULL || ((pathLength = strlen(path)) > B_PATH_NAME_LENGTH))
		return EINVAL;

	while (++i < pathLength) {
		const char *slash = strchr(&path[i], '/');
		struct stat st;

		if (slash == NULL)
			i = pathLength;
		else if (i != slash - path)
			i = slash - path;
		else
			continue;

		strlcpy(buffer, path, i + 1);
		if (stat(buffer, &st) < 0) {
			errno = 0;
			if (mkdir(buffer, mode) < 0)
				return errno;
		}
	}

	return 0;
}


//! The user's home: $HOME, else the password database.
static std::string
home_directory()
{
	const char* home = getenv("HOME");
	if (home != NULL && home[0] == '/')
		return home;
	const struct passwd* entry = getpwuid(getuid());
	if (entry != NULL && entry->pw_dir != NULL)
		return entry->pw_dir;
	return "/";
}


/*!	The absolute path in the environment variable \a name, else \a fallback
	below the home directory (the specification ignores relative paths).
*/
static std::string
xdg_directory(const char* name, const char* fallback)
{
	const char* value = getenv(name);
	if (value != NULL && value[0] == '/')
		return value;
	return home_directory() + "/" + fallback;
}


/*!	The directory \a key (such as "XDG_DESKTOP_DIR") of user-dirs.dirs,
	written there as "$HOME/name" or as an absolute path, or an empty
	string.
*/
static std::string
xdg_user_directory(const char* key)
{
	const std::string file = xdg_directory("XDG_CONFIG_HOME", ".config")
		+ "/user-dirs.dirs";
	FILE* input = fopen(file.c_str(), "r");
	if (input == NULL)
		return std::string();

	std::string result;
	const size_t keyLength = strlen(key);
	char line[B_PATH_NAME_LENGTH + 64];
	while (fgets(line, sizeof(line), input) != NULL) {
		if (strncmp(line, key, keyLength) != 0 || line[keyLength] != '=')
			continue;
		const char* value = line + keyLength + 1;
		if (*value != '"')
			continue;
		value++;
		const char* end = strchr(value, '"');
		if (end == NULL)
			continue;
		std::string path(value, end - value);
		if (path.compare(0, 6, "$HOME/") == 0)
			result = home_directory() + path.substr(5);
		else if (path == "$HOME")
			result = home_directory();
		else if (!path.empty() && path[0] == '/')
			result = path;
	}
	fclose(input);
	return result;
}


status_t
find_directory(directory_which which, dev_t /*device*/, bool createIt,
	char *returnedPath, int32 pathLength)
{
	std::string path;
	switch (which) {
		case B_DESKTOP_DIRECTORY:
			path = xdg_user_directory("XDG_DESKTOP_DIR");
			if (path.empty())
				path = home_directory() + "/Desktop";
			break;
		case B_TRASH_DIRECTORY:
			path = xdg_directory("XDG_DATA_HOME", ".local/share")
				+ "/Trash/files";
			break;
		case B_SYSTEM_TEMP_DIRECTORY:
		{
			const char* temp = getenv("TMPDIR");
			path = temp != NULL && temp[0] == '/' ? temp : "/tmp";
			break;
		}
		case B_SYSTEM_SETTINGS_DIRECTORY:
		case B_SYSTEM_ETC_DIRECTORY:
			path = "/etc";
			break;
		case B_SYSTEM_CACHE_DIRECTORY:
			path = "/var/cache";
			break;
		case B_SYSTEM_BIN_DIRECTORY:
			path = "/usr/bin";
			break;
		case B_USER_DIRECTORY:
			path = home_directory();
			break;
		case B_USER_CONFIG_DIRECTORY:
		case B_USER_SETTINGS_DIRECTORY:
			path = xdg_directory("XDG_CONFIG_HOME", ".config");
			break;
		case B_USER_DATA_DIRECTORY:
			path = xdg_directory("XDG_DATA_HOME", ".local/share");
			break;
		case B_USER_CACHE_DIRECTORY:
			path = xdg_directory("XDG_CACHE_HOME", ".cache");
			break;
		case B_USER_BIN_DIRECTORY:
			path = home_directory() + "/.local/bin";
			break;
		default:
			return B_BAD_VALUE;
	}

	if (path.size() >= (size_t)pathLength)
		return B_BUFFER_OVERFLOW;

	// create, if necessary
	status_t error = B_OK;
	struct stat st;
	if (createIt && stat(path.c_str(), &st) < 0)
		error = create_path(path.c_str(), 0755);

	if (error == B_OK)
		strlcpy(returnedPath, path.c_str(), pathLength);

	return error;
}


status_t
__find_directory(directory_which which, dev_t device, bool createIt,
	char *returnedPath, int32 pathLength)
{
	return find_directory(which, device, createIt, returnedPath, pathLength);
}
