/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Haiku's BString and BStringList.

#include <String.h>
#include <StringList.h>

#include <gtest/gtest.h>


namespace {


TEST(String, AppendsAndFormats)
{
	BString string("Beezer");
	string << " " << (int32)2 << '.' << (uint32)0;
	EXPECT_STREQ(string.String(), "Beezer 2.0");
	EXPECT_EQ(string.Length(), 10);

	BString formatted;
	formatted.SetToFormat("%s: %d files", "archive.zip", 12);
	EXPECT_STREQ(formatted.String(), "archive.zip: 12 files");
}


TEST(String, FindsAndReplaces)
{
	BString string("tar.gz and TAR.GZ");
	EXPECT_EQ(string.FindFirst("gz"), 4);
	EXPECT_EQ(string.FindLast("GZ"), 15);
	EXPECT_EQ(string.IFindFirst("TAR"), 0);
	EXPECT_EQ(string.IFindLast("tar"), 11);

	string.ReplaceAll("gz", "bz2");
	EXPECT_STREQ(string.String(), "tar.bz2 and TAR.GZ");
	string.ToLower();
	EXPECT_STREQ(string.String(), "tar.bz2 and tar.gz");

	BString part;
	string.CopyInto(part, 4, 3);
	EXPECT_STREQ(part.String(), "bz2");
	string.Truncate(7);
	EXPECT_STREQ(string.String(), "tar.bz2");
	string.RemoveFirst("tar.");
	EXPECT_STREQ(string.String(), "bz2");
}


TEST(String, CountsCharactersOfUtf8)
{
	BString string("Größe");
	EXPECT_EQ(string.Length(), 7);
	EXPECT_EQ(string.CountChars(), 5);
	EXPECT_TRUE(string.ICompare("GRÖSSE") != 0);
	EXPECT_TRUE(BString("abc") < BString("abd"));
}


TEST(StringList, SplitsAndJoins)
{
	BStringList list;
	ASSERT_TRUE(BString("zip,7z,tar").Split(",", true, list));
	ASSERT_EQ(list.CountStrings(), 3);
	EXPECT_STREQ(list.StringAt(1).String(), "7z");
	EXPECT_TRUE(list.HasString("tar"));
	list.Sort();
	EXPECT_STREQ(list.Join(" ").String(), "7z tar zip");
}


} // namespace
