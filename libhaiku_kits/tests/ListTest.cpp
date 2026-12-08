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
	// What is tested: Haiku's BList: AddItem() at the end and at an index, ItemAt(), IndexOf(),
	//   SortItems(), RemoveItem(), the copy constructor, MakeEmpty() and AddList().
	// Success criteria: Items land where they were added ("rar" inserted at 0), out-of-range
	//   ItemAt() gives nullptr, sorting orders rar, tar, zip, removing drops the item, and a copy
	//   keeps its two items after the original is emptied and can be added back.
	// Why it matters: Beezer's archivers and windows keep their entries, files and folders in
	//   BLists; a wrong index or a copy sharing storage would show wrong rows or lose entries of an
	//   archive.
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
