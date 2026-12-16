/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer's code uses Haiku's kits (global namespace) and NewGUI (namespace
// ngui) side by side, with "using namespace ngui": the kits' headers must
// not declare names NewGUI has (Message, MimeType), and the kits' integer
// types (int32 and the like) must be the standard's types NewGUI's API
// uses (std::int32_t).

#include <Entry.h>
#include <File.h>
#include <NodeInfo.h>
#include <Path.h>
#include <String.h>
#include <Volume.h>

#include <libngui/message.hpp>
#include <libngui/mime_type.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <type_traits>


using namespace ngui;


namespace {


static_assert(std::is_same_v<::int32, std::int32_t>);
static_assert(std::is_same_v<::uint32, std::uint32_t>);
static_assert(std::is_same_v<::int64, std::int64_t>);


TEST(Coexistence, NamesResolveWithUsingNamespace)
{
	// What is tested: Haiku's kits (BString, BPath) and NewGUI (Message, MimeType, four_char_code)
	//   used unqualified under "using namespace ngui", as Beezer's code uses them.
	// Success criteria: The test compiles without ambiguous names; the message returns the string
	//   and the int32 it was given, "application/x-gtar" is a valid MIME type and BPath("/tmp") has
	//   the leaf "tmp" (the static_asserts above check that int32, uint32 and int64 are the
	//   standard's types).
	// Why it matters: Beezer's sources mix both without qualifying names; a class declared by both
	//   or a differently sized int32 would break the build of every file or pass wrong values
	//   between the kits.

	// unqualified, as in Beezer's code
	Message message(four_char_code("TEST"));
	BString name("archive.tar.gz");
	int32 count = 3;
	(void)message.add_string("name", name.String());
	(void)message.add_int32("count", count);

	EXPECT_EQ(message.get_string("name", ""), std::string("archive.tar.gz"));
	EXPECT_EQ(message.get_int32("count", 0), 3);

	const MimeType type("application/x-gtar");
	EXPECT_TRUE(type.is_valid());
	BPath path("/tmp");
	EXPECT_STREQ(path.Leaf(), "tmp");
}


} // namespace
