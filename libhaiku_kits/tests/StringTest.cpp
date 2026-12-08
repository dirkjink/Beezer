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
	// What is tested: BString's << for strings, int32, char and uint32, Length(), and
	//   SetToFormat().
	// Success criteria: The result is "Beezer 2.0" of length 10; SetToFormat() gives "archive.zip:
	//   12 files".
	// Why it matters: Beezer builds its log lines, status texts and the names of split pieces
	//   (SetToFormat()) from BStrings; a wrong conversion would show wrong numbers or name the
	//   pieces wrongly.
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
	// What is tested: BString's FindFirst(), FindLast(), their case-insensitive forms,
	//   ReplaceAll(), ToLower(), CopyInto(), Truncate() and RemoveFirst().
	// Success criteria: Every position matches the text "tar.gz and TAR.GZ" (4, 15, 0, 11);
	//   replacing touches only the lowercase "gz"; the later steps give "tar.bz2 and tar.gz",
	//   "bz2", "tar.bz2" and "bz2".
	// Why it matters: The archivers, the type rules and the search (RegExString) parse and rewrite
	//   names with these functions; an off-by-one or a case mix-up would break listings and
	//   matches.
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
	// What is tested: BString with the UTF-8 text "Größe": Length(), CountChars(), ICompare() and
	//   operator<.
	// Success criteria: Length() counts 7 bytes and CountChars() 5 characters; "GRÖSSE" does not
	//   compare equal ignoring case (no ß folding); "abc" sorts before "abd".
	// Why it matters: Archives hold file names in UTF-8; mixing up bytes and characters would cut
	//   names in the middle of a character.
	BString string("Größe");
	EXPECT_EQ(string.Length(), 7);
	EXPECT_EQ(string.CountChars(), 5);
	EXPECT_TRUE(string.ICompare("GRÖSSE") != 0);
	EXPECT_TRUE(BString("abc") < BString("abd"));
}


TEST(String, CopiesWholeStringsAndTheirStarts)
{
	// What is tested: the copies into a BString's buffer: the constructor, SetTo() with a
	//   maximum beyond the string's end, Append(), Prepend() and Insert() of whole strings and of
	//   their first bytes, += and << for a bool.
	// Success criteria: Each step gives exactly the expected text and length.
	// Why it matters: Beezer builds paths, archive names and log lines this way; a copy a byte
	//   too short or too long would cut names or leave garbage in them. The copies use a helper
	//   of Beezer's instead of strncpy() (HaikuKits/README.md, "Warnungen").
	BString string("Beezer");
	EXPECT_STREQ(string.String(), "Beezer");
	EXPECT_EQ(string.Length(), 6);

	string.SetTo("zip", 10);
	EXPECT_STREQ(string.String(), "zip");
	EXPECT_EQ(string.Length(), 3);

	string.Append(".tar.gz", 4);
	EXPECT_STREQ(string.String(), "zip.tar");
	string.Prepend("archive", 3);
	EXPECT_STREQ(string.String(), "arczip.tar");
	string.Prepend("/");
	EXPECT_STREQ(string.String(), "/arczip.tar");
	string.Insert("-_-", 1, 4);
	EXPECT_STREQ(string.String(), "/arc-zip.tar");
	string.Insert("hive", 4);
	EXPECT_STREQ(string.String(), "/archive-zip.tar");
	string += ": ";
	string << true;
	EXPECT_STREQ(string.String(), "/archive-zip.tar: true");
	EXPECT_EQ(string.Length(), 22);
}


TEST(StringList, SplitsAndJoins)
{
	// What is tested: BString::Split() into a BStringList, StringAt(), HasString(), Sort() and
	//   Join().
	// Success criteria: "zip,7z,tar" splits into three strings with "7z" second; "tar" is found;
	//   sorted and joined with spaces they read "7z tar zip".
	// Why it matters: The port builds BString::Split() and BStringList from Haiku's sources, and
	//   code taken over from Haiku expects them to behave as there; a lost or merged item would
	//   drop data silently.
	BStringList list;
	ASSERT_TRUE(BString("zip,7z,tar").Split(",", true, list));
	ASSERT_EQ(list.CountStrings(), 3);
	EXPECT_STREQ(list.StringAt(1).String(), "7z");
	EXPECT_TRUE(list.HasString("tar"));
	list.Sort();
	EXPECT_STREQ(list.Join(" ").String(), "7z tar zip");
}


} // namespace
