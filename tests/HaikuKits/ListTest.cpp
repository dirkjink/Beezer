/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Haiku's BList.

#include <List.h>

#include <gtest/gtest.h>

#include <cstring>


namespace {


int
CompareStrings(const void* a, const void* b)
{
	return strcmp(*static_cast<const char* const*>(a), *static_cast<const char* const*>(b));
}


TEST(List, AddsRemovesAndSorts)
{
	const char* zip = "zip";
	const char* tar = "tar";
	const char* rar = "rar";

	BList list;
	EXPECT_TRUE(list.IsEmpty());
	EXPECT_TRUE(list.AddItem((void*)zip));
	EXPECT_TRUE(list.AddItem((void*)tar));
	EXPECT_TRUE(list.AddItem((void*)rar, 0));
	ASSERT_EQ(list.CountItems(), 3);
	EXPECT_EQ(list.ItemAt(0), rar);
	EXPECT_EQ(list.IndexOf((void*)tar), 2);
	EXPECT_EQ(list.ItemAt(3), nullptr);

	list.SortItems(CompareStrings);
	EXPECT_EQ(list.FirstItem(), rar);
	EXPECT_EQ(list.LastItem(), zip);

	EXPECT_TRUE(list.RemoveItem((void*)tar));
	EXPECT_FALSE(list.HasItem((void*)tar));
	EXPECT_EQ(list.CountItems(), 2);

	BList copy(list);
	list.MakeEmpty();
	EXPECT_EQ(copy.CountItems(), 2);
	EXPECT_TRUE(list.AddList(&copy));
	EXPECT_EQ(list.CountItems(), 2);
}


} // namespace
