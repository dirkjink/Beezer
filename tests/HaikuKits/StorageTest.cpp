/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Haiku's Storage Kit on Linux: entries, paths, directories, files, nodes
// with their attributes and types, and symbolic links, in a temporary
// directory.

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Path.h>
#include <SymLink.h>
#include <fs_attr.h>

#include <gtest/gtest.h>

#include <cerrno>
#include <cstring>
#include <atomic>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include <sys/xattr.h>

#include "TempDirectory.h"


namespace {


// Whether the file system of \a path takes user attributes (tmpfs does
// since Linux 6.6, older kernels not).
bool
SupportsAttributes(const std::string& path)
{
	const std::string probe = path + "/.xattr-probe";
	BFile file(probe.c_str(), B_CREATE_FILE | B_WRITE_ONLY);
	const bool supported = setxattr(probe.c_str(), "user.beezer-probe", "1", 1, 0) == 0
		|| errno != ENOTSUP;
	BEntry(probe.c_str()).Remove();
	return supported;
}


TEST(Storage, PathJoinsAndSplits)
{
	BPath path("/usr", "lib/../bin", true);
	ASSERT_EQ(path.InitCheck(), B_OK);
	EXPECT_STREQ(path.Path(), "/usr/bin");
	EXPECT_STREQ(path.Leaf(), "bin");

	BPath parent;
	ASSERT_EQ(path.GetParent(&parent), B_OK);
	EXPECT_STREQ(parent.Path(), "/usr");

	ASSERT_EQ(path.Append("env"), B_OK);
	EXPECT_STREQ(path.Path(), "/usr/bin/env");
}


TEST(Storage, EntryRefRoundTrip)
{
	TempDirectory temp;
	ASSERT_FALSE(temp.Path().empty());
	const std::string name = temp.Child("archive.zip");
	BFile file(name.c_str(), B_CREATE_FILE | B_WRITE_ONLY);
	ASSERT_EQ(file.InitCheck(), B_OK);

	BEntry entry(name.c_str());
	ASSERT_EQ(entry.InitCheck(), B_OK);
	EXPECT_TRUE(entry.Exists());

	entry_ref ref;
	ASSERT_EQ(entry.GetRef(&ref), B_OK);
	EXPECT_STREQ(ref.name, "archive.zip");

	// a ref leads back to the same path, as Beezer passes refs around
	BEntry fromRef(&ref);
	BPath path(&fromRef);
	ASSERT_EQ(path.InitCheck(), B_OK);
	EXPECT_EQ(std::string(path.Path()), name);

	entry_ref again;
	ASSERT_EQ(get_ref_for_path(name.c_str(), &again), B_OK);
	EXPECT_EQ(ref, again);
}


TEST(Storage, MissingEntry)
{
	TempDirectory temp;
	BEntry entry(temp.Child("missing").c_str());
	// an abstract entry: initialized, but not there
	EXPECT_EQ(entry.InitCheck(), B_OK);
	EXPECT_FALSE(entry.Exists());

	BFile file(temp.Child("missing").c_str(), B_READ_ONLY);
	EXPECT_EQ(file.InitCheck(), B_ENTRY_NOT_FOUND);
}


TEST(Storage, FileReadsWhatWasWritten)
{
	TempDirectory temp;
	const std::string name = temp.Child("data");
	{
		BFile file(name.c_str(), B_CREATE_FILE | B_ERASE_FILE | B_WRITE_ONLY);
		ASSERT_EQ(file.InitCheck(), B_OK);
		EXPECT_EQ(file.Write("Beezer", 6), 6);
	}
	BFile file(name.c_str(), B_READ_ONLY);
	ASSERT_EQ(file.InitCheck(), B_OK);
	off_t size = 0;
	ASSERT_EQ(file.GetSize(&size), B_OK);
	EXPECT_EQ(size, 6);
	char buffer[8] = {};
	EXPECT_EQ(file.ReadAt(1, buffer, 5), 5);
	EXPECT_STREQ(buffer, "eezer");

	// B_FAIL_IF_EXISTS refuses to create it again
	BFile again(name.c_str(), B_CREATE_FILE | B_FAIL_IF_EXISTS | B_WRITE_ONLY);
	EXPECT_EQ(again.InitCheck(), B_FILE_EXISTS);
}


TEST(Storage, DirectoryListsItsEntries)
{
	TempDirectory temp;
	BDirectory directory(temp.Path().c_str());
	ASSERT_EQ(directory.InitCheck(), B_OK);

	BFile file;
	ASSERT_EQ(directory.CreateFile("a.txt", &file), B_OK);
	BDirectory sub;
	ASSERT_EQ(directory.CreateDirectory("sub", &sub), B_OK);
	ASSERT_EQ(create_directory(temp.Child("deep/er/still").c_str(), 0755), B_OK);

	EXPECT_EQ(directory.CountEntries(), 3);
	std::set<std::string> names;
	BEntry entry;
	directory.Rewind();
	while (directory.GetNextEntry(&entry) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		ASSERT_EQ(entry.GetName(name), B_OK);
		names.insert(name);
	}
	EXPECT_EQ(names, (std::set<std::string>{"a.txt", "sub", "deep"}));

	EXPECT_TRUE(directory.Contains("sub", B_DIRECTORY_NODE));
	EXPECT_FALSE(directory.Contains("a.txt", B_DIRECTORY_NODE));
}


TEST(Storage, EntryMovesAndRemoves)
{
	TempDirectory temp;
	BFile(temp.Child("old").c_str(), B_CREATE_FILE | B_WRITE_ONLY);
	ASSERT_EQ(create_directory(temp.Child("target").c_str(), 0755), B_OK);

	BEntry entry(temp.Child("old").c_str());
	ASSERT_EQ(entry.Rename("new"), B_OK);
	EXPECT_FALSE(BEntry(temp.Child("old").c_str()).Exists());

	BDirectory target(temp.Child("target").c_str());
	ASSERT_EQ(entry.MoveTo(&target), B_OK);
	EXPECT_TRUE(BEntry(temp.Child("target/new").c_str()).Exists());

	BEntry parent;
	ASSERT_EQ(entry.GetParent(&parent), B_OK);
	BPath parentPath(&parent);
	EXPECT_EQ(std::string(parentPath.Path()), temp.Child("target"));

	ASSERT_EQ(entry.Remove(), B_OK);
	EXPECT_FALSE(BEntry(temp.Child("target/new").c_str()).Exists());
}


TEST(Storage, SymLinkReadsItsTarget)
{
	TempDirectory temp;
	BDirectory directory(temp.Path().c_str());
	BSymLink link;
	ASSERT_EQ(directory.CreateSymLink("link", "elsewhere/file", &link), B_OK);

	char target[B_PATH_NAME_LENGTH];
	EXPECT_EQ(link.ReadLink(target, sizeof(target)), 14);
	EXPECT_STREQ(target, "elsewhere/file");
	EXPECT_TRUE(BEntry(temp.Child("link").c_str()).IsSymLink());
}


TEST(Storage, NodeKeepsAttributesAndType)
{
	TempDirectory temp;
	if (!SupportsAttributes(temp.Path()))
		GTEST_SKIP() << "no extended attributes on " << temp.Path();

	const std::string name = temp.Child("typed");
	BFile(name.c_str(), B_CREATE_FILE | B_WRITE_ONLY);
	BNode node(name.c_str());
	ASSERT_EQ(node.InitCheck(), B_OK);

	const int32 value = 42;
	EXPECT_EQ(node.WriteAttr("beezer:value", B_INT32_TYPE, 0, &value, sizeof(value)),
		(ssize_t)sizeof(value));
	attr_info info;
	ASSERT_EQ(node.GetAttrInfo("beezer:value", &info), B_OK);
	EXPECT_EQ(info.type, (type_code)B_INT32_TYPE);
	EXPECT_EQ(info.size, (off_t)sizeof(value));
	int32 read = 0;
	EXPECT_EQ(node.ReadAttr("beezer:value", B_INT32_TYPE, 0, &read, sizeof(read)),
		(ssize_t)sizeof(read));
	EXPECT_EQ(read, 42);

	BNodeInfo nodeInfo(&node);
	ASSERT_EQ(nodeInfo.SetType("application/zip"), B_OK);
	char type[B_MIME_TYPE_LENGTH];
	ASSERT_EQ(nodeInfo.GetType(type), B_OK);
	EXPECT_STREQ(type, "application/zip");

	ASSERT_EQ(node.RemoveAttr("beezer:value"), B_OK);
	EXPECT_EQ(node.GetAttrInfo("beezer:value", &info), B_ENTRY_NOT_FOUND);
}



// Beezer's windows and archivers use the kit from several threads at once: the descriptors and
// the paths of the directories are shared by all of them
TEST(Storage, OpensFilesFromManyThreads)
{
	TempDirectory temp;
	ASSERT_EQ(create_directory(temp.Child("dir").c_str(), 0755), B_OK);
	{
		BFile file(temp.Child("dir/file").c_str(), B_WRITE_ONLY | B_CREATE_FILE);
		ASSERT_EQ(file.Write("data", 4), 4);
	}

	std::atomic<int> failures{0};
	std::vector<std::thread> threads;
	for (int t = 0; t < 8; t++) {
		threads.emplace_back([&temp, &failures]() {
			for (int i = 0; i < 200; i++) {
				BDirectory dir(temp.Child("dir").c_str());
				BEntry entry(&dir, "file");
				BNode node(&entry);
				BPath path;
				char buffer[4];
				BFile file(&entry, B_READ_ONLY);
				if (dir.InitCheck() != B_OK || node.InitCheck() != B_OK
						|| entry.GetPath(&path) != B_OK || file.Read(buffer, 4) != 4
						|| std::string(path.Path()) != temp.Child("dir/file")) {
					failures++;
				}
			}
		});
	}
	for (std::thread& thread : threads)
		thread.join();
	EXPECT_EQ(failures.load(), 0);
}

} // namespace
