/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer's string helpers (AppUtils).

#include <libbeezer/app_utils.hpp>

#include <gtest/gtest.h>

#include <memory>
#include <string>

namespace beezer {

namespace {

std::string extension_of(const char* name, int length = 4) {
  std::unique_ptr<char[]> result(extension(name, length));
  return result ? result.get() : "<none>";
}

TEST(AppUtils, ExtensionIsLowercaseAndShort) {
  // What is tested: extension() of AppUtils with the default length of 4, for
  // names with and
  //   without a dot.
  // Success criteria: The extension comes back in lowercase ("archive.TAR"
  // gives "tar"); "html",
  //   "c" and ".c" are found; no dot, a one-letter or an empty name give none;
  //   a dot further back than the last five characters gives none
  //   ("file.longer"); a trailing dot gives an empty extension.
  // Why it matters: The archivers choose the icon of each entry by its
  // extension
  //   (bitmap_for_extension()); a case-sensitive or too long match would show
  //   the wrong icon in the list.
  EXPECT_EQ(extension_of("archive.TAR"), "tar");
  EXPECT_EQ(extension_of("page.html"), "html");
  EXPECT_EQ(extension_of("b.c"), "c");
  EXPECT_EQ(extension_of(".c"), "c");
  EXPECT_EQ(extension_of("noext"), "<none>");
  EXPECT_EQ(extension_of("x"), "<none>");
  EXPECT_EQ(extension_of(""), "<none>");
  // only a dot among the last five characters counts
  EXPECT_EQ(extension_of("file.longer"), "<none>");
  EXPECT_EQ(extension_of("trailing."), "");
}

TEST(AppUtils, PathsAndCounts) {
  // What is tested: leaf_from_path(), final_path_component(),
  // last_occurrence(), count_chars_in_front()
  //   and parent_path() with the slash cut off.
  // Success criteria: The leaf of "dir/sub/c.png" is "c.png"; the final
  // component of "dir/sub/"
  //   is "sub/"; the path has 2 slashes; 3 spaces and 2 dashes are counted in
  //   front; the parent path is "dir/sub".
  // Why it matters: The archivers build the folder tree of the list from these
  // (last_occurrence()
  //   is the folder level, parent_path() the parent row) and parse the
  //   programs' output; a wrong value would put entries under the wrong folder.
  EXPECT_STREQ(leaf_from_path("dir/sub/c.png"), "c.png");
  EXPECT_STREQ(final_path_component("dir/sub/"), "sub/");
  EXPECT_EQ(last_occurrence("dir/sub/c.png", '/'), 2);
  char spaces[] = "   testing:";
  EXPECT_EQ(count_chars_in_front(spaces, ' '), 3);
  char dashes[] = "--x";
  EXPECT_EQ(count_chars_in_front(dashes, '-'), 2);

  std::unique_ptr<char, decltype(&free)> parent(
      parent_path("dir/sub/c.png", true), &free);
  EXPECT_STREQ(parent.get(), "dir/sub");
}

TEST(AppUtils, BytesAndWildcards) {
  // What is tested: string_from_bytes() for bytes and KiB, and
  // supress_wildcards() for a name with
  //   wildcards.
  // Success criteria: 512 gives "512 bytes" and 2048 "2.00 KiB"; "a*b?[c]"
  // becomes "a\*b?\[c]"
  //   (the star and the open bracket escaped).
  // Why it matters: Paths go to the archive programs (tar, 7z, lha) through
  // supress_wildcards();
  //   an unescaped wildcard would make a program act on other entries than the
  //   one named.
  EXPECT_STREQ(string_from_bytes(512).String(), "512 bytes");
  EXPECT_STREQ(string_from_bytes(2048).String(), "2.00 KiB");
  EXPECT_STREQ(supress_wildcards("a*b?[c]").String(), "a\\*b?\\[c]");
}

}  // namespace

}  // namespace beezer
