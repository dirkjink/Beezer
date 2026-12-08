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
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "TempDirectory.hpp"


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
	// What is tested: BPath from a directory and a relative leaf with normalization ("/usr" +
	//   "lib/../bin"), GetParent() and Append().
	// Success criteria: The path is normalized to "/usr/bin" with the leaf "bin"; its parent is
	//   "/usr"; appending "env" gives "/usr/bin/env".
	// Why it matters: Beezer builds the paths of archives, extraction folders and temporary files
	//   with BPath; a wrong normalization or join would open or write the wrong file.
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
	// What is tested: An entry_ref taken from the BEntry of a new file, turned back into a BEntry
	//   and a BPath, and get_ref_for_path() for the same path.
	// Success criteria: The ref names "archive.zip", leads back to exactly the original path, and
	//   equals the ref get_ref_for_path() returns.
	// Why it matters: Beezer passes files around as entry_refs, as on Haiku (opening archives,
	//   recent lists, extraction targets); a ref that did not lead back to its path would open
	//   another file or none.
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
	// What is tested: BEntry and BFile for a path that does not exist.
	// Success criteria: The BEntry initializes (B_OK) as an abstract entry but does not exist;
	//   opening the file read-only fails with B_ENTRY_NOT_FOUND.
	// Why it matters: Beezer names archives and folders before they exist (a new archive, an
	//   extraction folder), so such entries must be usable, while opening a missing file must fail
	//   with the error Beezer checks for.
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
	// What is tested: BFile writing "Beezer" into a new file, GetSize() and ReadAt() at an offset,
	//   and creating the file again with B_FAIL_IF_EXISTS.
	// Success criteria: Six bytes are written and the size is 6; ReadAt(1, 5) gives "eezer";
	//   creating the existing file with B_FAIL_IF_EXISTS fails with B_FILE_EXISTS.
	// Why it matters: The preferences, the rules, the file splitter and joiner and the archivers
	//   (the tar archiver reads its magic at an offset) go through BFile; wrong sizes or offsets
	//   would corrupt data, and an ignored B_FAIL_IF_EXISTS would overwrite a user's file.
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
	// What is tested: BDirectory::CreateFile(), CreateDirectory(), create_directory() of a nested
	//   path, CountEntries(), iterating with Rewind() and GetNextEntry(), and Contains() with a
	//   node kind.
	// Success criteria: The directory counts and lists exactly a.txt, sub and deep (not the nested
	//   folders); Contains() finds "sub" as a directory but not "a.txt".
	// Why it matters: Beezer walks folders when it adds them to an archive or copies extracted
	//   files; a missed or doubled entry would leave files out of an archive or add them twice.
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
	// What is tested: BEntry::Rename(), MoveTo() into another directory, GetParent() and Remove().
	// Success criteria: After the rename the old name is gone; after the move the file is at
	//   target/new and its parent is the target directory; after Remove() it is gone.
	// Why it matters: Beezer replaces and cleans up files through BEntry (QuickCreate removes the
	//   archive it overwrites, the joiner a partial result); an entry that did not follow its file
	//   would make it act on the wrong file.
	TempDirectory temp;
	ASSERT_EQ(BFile(temp.Child("old").c_str(), B_CREATE_FILE | B_WRITE_ONLY).InitCheck(), B_OK);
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
	// What is tested: BDirectory::CreateSymLink() and BSymLink::ReadLink() for a relative target.
	// Success criteria: ReadLink() returns the 14 characters of "elsewhere/file" and the entry is a
	//   symbolic link.
	// Why it matters: Archives hold symbolic links, and Beezer copies them as links (FSUtils); a
	//   wrong target or length would turn them into broken links or copies of the wrong file.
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
	// What is tested: Extended attributes of a BNode (WriteAttr(), GetAttrInfo(), ReadAttr(),
	//   RemoveAttr()) and the MIME type of a file through BNodeInfo, on Linux's user xattrs;
	//   skipped where the file system has none.
	// Success criteria: The int32 attribute keeps its type, size and value 42; the type
	//   "application/zip" reads back; after removal the attribute is not found (B_ENTRY_NOT_FOUND).
	// Why it matters: The archivers give a new archive its MIME type, and the joiner and FSUtils
	//   copy attributes as on Haiku's BFS; if the port lost them, archives would lose their type
	//   and copies their metadata.
	TempDirectory temp;
	if (!SupportsAttributes(temp.Path()))
		GTEST_SKIP() << "no extended attributes on " << temp.Path();

	const std::string name = temp.Child("typed");
	ASSERT_EQ(BFile(name.c_str(), B_CREATE_FILE | B_WRITE_ONLY).InitCheck(), B_OK);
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


// The names fs_read_attr_dir() lists for path until its end
static std::set<std::string>
AttributeNames(const std::string& path)
{
	std::set<std::string> names;
	DIR* dir = fs_open_attr_dir(path.c_str());
	if (dir == NULL)
		return names;
	while (dirent* entry = fs_read_attr_dir(dir))
		names.insert(entry->d_name);
	fs_close_attr_dir(dir);
	return names;
}


TEST(Storage, AttributeDirectoryOfAPath)
{
	// What is tested: fs_open_attr_dir() for the path of a file, of a symbolic link to it and of a
	//   missing entry; skipped where the file system has no extended attributes.
	// Success criteria: The file lists its attribute "beezer:value"; the link lists its own
	//   attributes, not the file's; the missing entry gives NULL with B_ENTRY_NOT_FOUND.
	// Why it matters: BNode::GetNextAttrName() reads this directory when FSUtils and the joiner
	//   copy attributes. A link must not report its target's attributes, and the directory opens
	//   a file in one step (O_NOFOLLOW), so a file replaced by a link in between cannot make it
	//   follow the link.
	TempDirectory temp;
	if (!SupportsAttributes(temp.Path()))
		GTEST_SKIP() << "no extended attributes on " << temp.Path();

	const std::string name = temp.Child("file");
	ASSERT_EQ(BFile(name.c_str(), B_CREATE_FILE | B_WRITE_ONLY).InitCheck(), B_OK);
	BNode node(name.c_str());
	const int32 value = 42;
	ASSERT_EQ(node.WriteAttr("beezer:value", B_INT32_TYPE, 0, &value, sizeof(value)),
		(ssize_t)sizeof(value));
	ASSERT_EQ(symlink(name.c_str(), temp.Child("link").c_str()), 0);

	EXPECT_EQ(AttributeNames(name).count("beezer:value"), 1u);
	DIR* linkDir = fs_open_attr_dir(temp.Child("link").c_str());
	ASSERT_NE(linkDir, nullptr);
	fs_close_attr_dir(linkDir);
	EXPECT_EQ(AttributeNames(temp.Child("link")).count("beezer:value"), 0u);

	EXPECT_EQ(fs_open_attr_dir(temp.Child("missing").c_str()), nullptr);
	EXPECT_EQ((int)errno, B_ENTRY_NOT_FOUND);
}



// Beezer's windows and archivers use the kit from several threads at once: the descriptors and
// the paths of the directories are shared by all of them
TEST(Storage, OpensFilesFromManyThreads)
{
	// What is tested: BDirectory, BEntry, BNode, BPath and BFile created and used by eight threads
	//   at once, 200 times each, for the same file.
	// Success criteria: No thread sees a failed initialization, a wrong path or a short read (no
	//   failures counted).
	// Why it matters: Beezer's windows and archivers use the kit from several threads, and the port
	//   shares the descriptors and directory paths between them; a race would make operations fail
	//   at random.
	TempDirectory temp;
	ASSERT_EQ(create_directory(temp.Child("dir").c_str(), 0755), B_OK);
	{
		BFile file(temp.Child("dir/file").c_str(), B_WRITE_ONLY | B_CREATE_FILE);
		ASSERT_EQ(file.Write("data", 4), 4);
	}

	std::atomic<int> failures{0};
	std::vector<std::thread> threads;
	threads.reserve(8);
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


TEST(Storage, SetsTheTimesOfAnOpenFile)
{
	// What is tested: Haiku's futimens() (_haiku_build_futimens()) on a descriptor of the
	//   system, which Haiku's descriptor table does not know.
	// Success criteria: It returns 0, and stat() gives the access and modification times it set.
	// Why it matters: Haiku's version passed the descriptor on to utimensat() without a path,
	//   which glibc does not allow; Beezer's version calls the system's futimens()
	//   (HaikuKits/README.md, "Fehlerkorrekturen").
	TempDirectory temp;
	const std::string name = temp.Child("file");
	const int fd = ::open(name.c_str(), O_CREAT | O_WRONLY, 0644);
	ASSERT_GE(fd, 0);
	const struct timespec times[2] = {{1000000000, 0}, {1200000000, 500}};
	EXPECT_EQ(_haiku_build_futimens(fd, times), 0);
	::close(fd);

	struct stat st = {};
	ASSERT_EQ(::stat(name.c_str(), &st), 0);
	EXPECT_EQ(st.st_atim.tv_sec, 1000000000);
	EXPECT_EQ(st.st_mtim.tv_sec, 1200000000);
	EXPECT_EQ(st.st_mtim.tv_nsec, 500);
}

} // namespace
