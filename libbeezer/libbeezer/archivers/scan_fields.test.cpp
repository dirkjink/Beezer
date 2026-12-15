/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Reading the fields of a line of an archive program's listing, as the
// archivers do in place of sscanf().

#include <libbeezer/archivers/scan_fields.hpp>

#include <gtest/gtest.h>

#include <array>

namespace beezer::details {

namespace {

TEST(ScanFields, ReadsTheFieldsOfAListingLine) {
  // What is tested: scan_fields() with the format of tar's listing on a line
  //   tar prints.
  // Success criteria: All nine fields are read: the permissions, the owner,
  //   the size, the date and time in their parts, and the path with the space
  //   before it (%[^\n] directly after a field keeps it, as with sscanf()).
  // Why it matters: The archivers read every entry of an archive this way; a
  //   field read differently shows a wrong size, date or path in the list.
  std::array<char, 64> perm{};
  std::array<char, 64> owner{};
  std::array<char, 64> size{};
  std::array<char, 64> year{};
  std::array<char, 64> month{};
  std::array<char, 64> day{};
  std::array<char, 64> hour{};
  std::array<char, 64> minute{};
  std::array<char, 64> path{};
  const int count =
      scan_fields("-rw-r--r-- user/group 6 2024-01-02 03:04 dir/a b.txt\n",
                  "%[^ ] %[^ ] %[0-9] %[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9]%[^\n]",
                  {perm, owner, size, year, month, day, hour, minute, path});

  EXPECT_EQ(count, 9);
  EXPECT_STREQ(perm.data(), "-rw-r--r--");
  EXPECT_STREQ(owner.data(), "user/group");
  EXPECT_STREQ(size.data(), "6");
  EXPECT_STREQ(year.data(), "2024");
  EXPECT_STREQ(month.data(), "01");
  EXPECT_STREQ(day.data(), "02");
  EXPECT_STREQ(hour.data(), "03");
  EXPECT_STREQ(minute.data(), "04");
  EXPECT_STREQ(path.data(), " dir/a b.txt");
}

TEST(ScanFields, StopsWhereTheLineDoesNotMatch) {
  // What is tested: scan_fields() on lines that do not fit the format, with
  //   white space of any amount and a field shorter than the text.
  // Success criteria: White space in the format matches several spaces and
  //   none; reading stops at the first directive that does not match and
  //   leaves the fields after it as they were; a field gets as much of its
  //   text as fits, with a null.
  // Why it matters: Listings hold lines of other forms (headers, totals,
  //   broken archives); they must leave the fields untouched, as sscanf() did,
  //   and no line may write past a field.
  std::array<char, 8> first{};
  std::array<char, 8> second{};
  EXPECT_EQ(scan_fields("12   34", "%[0-9] %[0-9]", {first, second}), 2);
  EXPECT_STREQ(first.data(), "12");
  EXPECT_STREQ(second.data(), "34");
  EXPECT_EQ(scan_fields("ab12", "%[a-z] %[0-9]", {first, second}), 2);
  EXPECT_STREQ(first.data(), "ab");
  EXPECT_STREQ(second.data(), "12");

  std::array<char, 8> kept{'k', 'e', 'p', 't', '\0'};
  EXPECT_EQ(scan_fields("56-x", "%[0-9]-%[0-9]", {first, kept}), 1);
  EXPECT_STREQ(first.data(), "56");
  EXPECT_STREQ(kept.data(), "kept");
  EXPECT_EQ(scan_fields("total 3", "%[0-9]", {first}), 0);
  EXPECT_EQ(scan_fields("", "%[^ ]", {first}), 0);

  std::array<char, 4> small{};
  EXPECT_EQ(scan_fields("abcdefg", "%[^ ]", {small}), 1);
  EXPECT_STREQ(small.data(), "abc");
}

}  // namespace

}  // namespace beezer::details
