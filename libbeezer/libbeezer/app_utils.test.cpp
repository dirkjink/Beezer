/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer's string helpers (AppUtils).

#include <libbeezer/app_utils.hpp>

#include <gtest/gtest.h>

#include <memory>
#include <string>

namespace {

std::string ExtensionOf(const char* name, int length = 4) {
  std::unique_ptr<char[]> extension(Extension(name, length));
  return extension ? extension.get() : "<none>";
}

TEST(AppUtils, ExtensionIsLowercaseAndShort) {
  // What is tested: Extension() of AppUtils with the default length of 4, for
  // names with and
  //   without a dot.
  // Success criteria: The extension comes back in lowercase ("archive.TAR"
  // gives "tar"); "html",
  //   "c" and ".c" are found; no dot, a one-letter or an empty name give none;
  //   a dot further back than the last five characters gives none
  //   ("file.longer"); a trailing dot gives an empty extension.
  // Why it matters: The archivers choose the icon of each entry by its
  // extension
  //   (BitmapForExtension()); a case-sensitive or too long match would show the
  //   wrong icon in the list.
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

TEST(AppUtils, PathsAndCounts) {
  // What is tested: LeafFromPath(), FinalPathComponent(), LastOccurrence(),
  // CountCharsInFront()
  //   and ParentPath() with the slash cut off.
  // Success criteria: The leaf of "dir/sub/c.png" is "c.png"; the final
  // component of "dir/sub/"
  //   is "sub/"; the path has 2 slashes; 3 spaces and 2 dashes are counted in
  //   front; the parent path is "dir/sub".
  // Why it matters: The archivers build the folder tree of the list from these
  // (LastOccurrence()
  //   is the folder level, ParentPath() the parent row) and parse the programs'
  //   output; a wrong value would put entries under the wrong folder.
  EXPECT_STREQ(LeafFromPath("dir/sub/c.png"), "c.png");
  EXPECT_STREQ(FinalPathComponent("dir/sub/"), "sub/");
  EXPECT_EQ(LastOccurrence("dir/sub/c.png", '/'), 2);
  char spaces[] = "   testing:";
  EXPECT_EQ(CountCharsInFront(spaces, ' '), 3);
  char dashes[] = "--x";
  EXPECT_EQ(CountCharsInFront(dashes, '-'), 2);

  std::unique_ptr<char, decltype(&free)> parent(
      ParentPath("dir/sub/c.png", true), &free);
  EXPECT_STREQ(parent.get(), "dir/sub");
}

TEST(AppUtils, BytesAndWildcards) {
  // What is tested: StringFromBytes() for bytes and KiB, and SupressWildcards()
  // for a name with
  //   wildcards.
  // Success criteria: 512 gives "512 bytes" and 2048 "2.00 KiB"; "a*b?[c]"
  // becomes "a\*b?\[c]"
  //   (the star and the open bracket escaped).
  // Why it matters: Paths go to the archive programs (tar, 7z, lha) through
  // SupressWildcards();
  //   an unescaped wildcard would make a program act on other entries than the
  //   one named.
  EXPECT_STREQ(StringFromBytes(512).String(), "512 bytes");
  EXPECT_STREQ(StringFromBytes(2048).String(), "2.00 KiB");
  EXPECT_STREQ(SupressWildcards("a*b?[c]").String(), "a\\*b?\\[c]");
}

}  // namespace
