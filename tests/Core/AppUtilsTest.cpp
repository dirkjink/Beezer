/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer's string helpers (AppUtils).

#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "AppUtils.h"


namespace {


std::string
ExtensionOf(const char* name, int length = 4)
{
	std::unique_ptr<char[]> extension(Extension(name, length));
	return extension ? extension.get() : "<none>";
}


TEST(AppUtils, ExtensionIsLowercaseAndShort)
{
	EXPECT_EQ(ExtensionOf("archive.TAR"), "tar");
	EXPECT_EQ(ExtensionOf("page.html"), "html");
	EXPECT_EQ(ExtensionOf("b.c"), "c");
	EXPECT_EQ(ExtensionOf(".c"), "c");
	EXPECT_EQ(ExtensionOf("noext"), "<none>");
	EXPECT_EQ(ExtensionOf("x"), "<none>");
	EXPECT_EQ(ExtensionOf(""), "<none>");
	// only a dot among the last five characters counts
	EXPECT_EQ(ExtensionOf("file.longer"), "<none>");
	EXPECT_EQ(ExtensionOf("trailing."), "");
}


TEST(AppUtils, PathsAndCounts)
{
	EXPECT_STREQ(LeafFromPath("dir/sub/c.png"), "c.png");
	EXPECT_STREQ(FinalPathComponent("dir/sub/"), "sub/");
	EXPECT_EQ(LastOccurrence("dir/sub/c.png", '/'), 2);
	char spaces[] = "   testing:";
	EXPECT_EQ(CountCharsInFront(spaces, ' '), 3);
	char dashes[] = "--x";
	EXPECT_EQ(CountCharsInFront(dashes, '-'), 2);

	std::unique_ptr<char, decltype(&free)> parent(ParentPath("dir/sub/c.png", true), &free);
	EXPECT_STREQ(parent.get(), "dir/sub");
}


TEST(AppUtils, BytesAndWildcards)
{
	EXPECT_STREQ(StringFromBytes(512).String(), "512 bytes");
	EXPECT_STREQ(StringFromBytes(2048).String(), "2.00 KiB");
	EXPECT_STREQ(SupressWildcards("a*b?[c]").String(), "a\\*b?\\[c]");
}


} // namespace
