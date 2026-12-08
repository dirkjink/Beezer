/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer's code uses Haiku's kits (global namespace) and NewGUI (namespace
// ngui) side by side, with "using namespace ngui": the kits' headers must
// not declare classes NewGUI has (BMessage, BBitmap, BMimeType), and the
// types both define (int32 and the like) must be the same.

#include <Entry.h>
#include <File.h>
#include <NodeInfo.h>
#include <Path.h>
#include <String.h>
#include <Volume.h>

#include <libngui/Message.hpp>
#include <libngui/MimeType.hpp>
#include <libngui/SupportDefs.hpp>

#include <gtest/gtest.h>

#include <type_traits>


using namespace ngui;


namespace {


static_assert(std::is_same_v<::int32, ngui::int32>);
static_assert(std::is_same_v<::uint32, ngui::uint32>);
static_assert(std::is_same_v<::int64, ngui::int64>);


TEST(Coexistence, NamesResolveWithUsingNamespace)
{
	// What is tested: Haiku's kits (BString, BPath) and NewGUI (BMessage, BMimeType, FourCharCode,
	//   min_c) used unqualified under "using namespace ngui", as Beezer's code uses them.
	// Success criteria: The test compiles without ambiguous names; the message returns the string
	//   and the int32 it was given, "application/x-gtar" is a valid MIME type, BPath("/tmp") has
	//   the leaf "tmp" and min_c(2, 3) is 2 (the static_asserts above check that int32, uint32 and
	//   int64 are one type).
	// Why it matters: Beezer's sources mix both without qualifying names; a class declared by both
	//   or a differently sized int32 would break the build of every file or pass wrong values
	//   between the kits.

	// unqualified, as in Beezer's code
	BMessage message(FourCharCode("TEST"));
	BString name("archive.tar.gz");
	int32 count = 3;
	(void)message.AddString("name", name.String());
	(void)message.AddInt32("count", count);

	EXPECT_EQ(message.GetString("name", ""), std::string("archive.tar.gz"));
	EXPECT_EQ(message.GetInt32("count", 0), 3);

	const BMimeType type("application/x-gtar");
	EXPECT_TRUE(type.IsValid());
	BPath path("/tmp");
	EXPECT_STREQ(path.Leaf(), "tmp");
	EXPECT_EQ(min_c(2, 3), 2);
}


} // namespace
