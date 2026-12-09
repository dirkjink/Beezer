/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Copying files and folders into a folder, as Beezer does before it adds
// them to an archive.

#include <beezer/fs_utils/fs_utils.hpp>

#include <beezer/private/temp_directory.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <Node.h>
#include <SupportDefs.h>
#include <TypeConstants.h>
#include <fs_attr.h>
#include <gtest/gtest.h>
#include <libbeezer/shared.hpp>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>

namespace beezer_app {

namespace {

std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The string attribute name of the node at path, or "" if it has none
std::string string_attribute(const std::string& path, const char* name) {
  const BNode node(path.c_str());
  attr_info info;
  if (node.GetAttrInfo(name, &info) != B_OK) {
    return {};
  }
  std::string value(static_cast<size_t>(info.size), '\0');
  (void)node.ReadAttr(name, B_STRING_TYPE, 0, value.data(), value.size());
  return value;
}

TEST(FsUtils, CopiesAFolderWithItsAttributes) {
  // What is tested: copy_directory() copying the folder source, with a file
  //   and a string attribute on the folder, into the folder dest.
  // Success criteria: dest/source holds the file with its content and has the
  //   attribute; dest itself has no attribute.
  // Why it matters: A folder's attributes, such as its custom icon, belong to
  //   the copy; Haiku's version wrote them on the folder the copy went into,
  //   which lost them and changed a folder of the user.
  const details::TempDirectory temp;
  std::filesystem::create_directories(temp.child("source"));
  std::filesystem::create_directories(temp.child("dest"));
  std::ofstream(temp.child("source/a.txt")) << "alpha\n";
  BNode source_node(temp.child("source").c_str());
  const std::string value = "folder attribute";
  const auto written = source_node.WriteAttr("beezer:test", B_STRING_TYPE, 0,
                                             value.data(), value.size());
  ASSERT_TRUE(std::cmp_equal(written, value.size()));

  BEntry source(temp.child("source").c_str());
  BDirectory dest(temp.child("dest").c_str());
  volatile bool cancel = false;
  EXPECT_EQ(copy_directory(&source, &dest, nullptr, &cancel), BZR_DONE);

  EXPECT_EQ(read_file(temp.child("dest/source/a.txt")), "alpha\n");
  EXPECT_EQ(string_attribute(temp.child("dest/source"), "beezer:test"), value);
  EXPECT_EQ(string_attribute(temp.child("dest"), "beezer:test"), "");
}

}  // namespace

}  // namespace beezer_app
