/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _HASH_TABLE_H
#define _HASH_TABLE_H

#include <libbeezer/export.hpp>

#include <SupportDefs.h>

#include <libbeezer/NewGUI.hpp>

class BList;

class ListEntry;

//! The sizes of a HashTable: prime numbers, ending with 0.
const int32 kTableSizes[] =
{
    1021, 1597, 2039, 4093, 8191, 16381, 32749, 65521, 131071, 262139,
    524287, 1048573, 2097143, 4194301, 8388593, 16777213, 33554393, 67108859,
    134217689, 268435399, 536870909, 0
};

/*!
	\brief A path in a HashTable, with the row of the archive's list that shows it.
*/
class LIBBEEZER_EXPORT HashEntry
{
    public:
        HashEntry();
        //! Deletes the path (new[]), not the row: the window owns it.
        ~HashEntry();

        const char*         m_pathStr;  //!< The path in the archive, owned (new[]).
        ListEntry*          m_clvItem;  //!< The row that shows the path; NULL until it has one.
        HashEntry*          m_next;     //!< The next entry of the same bucket.
};

/*!
	\brief The paths of an archive, files and folders, for finding them quickly.

	A chained hash table of a fixed number of buckets: OptimalSize() picks a
	prime from kTableSizes. An Archiver fills it in FillLists(), and the
	window finds the rows of the paths it gets back from an archive program.
	Find() remembers the last entry it found, which helps the readers, that
	look up the same folder for each of its files.
*/
class LIBBEEZER_EXPORT HashTable
{
    public:
        //! A table of \a sizeOfTable buckets, see OptimalSize().
        HashTable(int32 sizeOfTable);
        ~HashTable();

        //! Deletes every entry and the buckets; the table is unusable afterwards.
        void                DeleteTable();
        //! Whether \a str is in the table.
        bool                IsFound(const char* str);
        //! Removes and deletes the entry; whether it was in the table.
        bool                Delete(HashEntry* entry);
        //! Removes and deletes the entry of \a str; whether there was one.
        bool                Delete(char* str);
        //! The number of entries.
        int32               CountItems() const;
        //! The number of buckets.
        int32               TableSize() const;
        //! The entry of \a str, added if there was none. \a wasFound tells which; with
        //! \a copyInput false the table takes \a str (new[]) instead of copying it, if it adds it.
        HashEntry*          Insert(char* str, bool* wasFound = NULL, bool copyInput = true);
        //! The entry of \a str, or NULL.
        HashEntry*          Find(const char* str);
        //! The first entry of bucket \a bucket (0 to TableSize() - 1), or NULL; the others follow
        //! through HashEntry::m_next.
        HashEntry*          ItemAt(int32 bucket) const;
        //! The entry Insert() or ForceInsert() added last, or NULL if it was deleted since.
        HashEntry*          LastAddedEntry() const;
        //! Adds an entry for \a str whether the table has one or not (for archives that hold a
        //! path more than once); \a copyInput as for Insert().
        HashEntry*          ForceInsert(const char* str, bool copyInput = true);
        //! Adds \a directoryPath to the field \a fieldName of \a message, and the rows of every
        //! entry whose path contains it to \a folderList (folders) or \a fileList (files).
        //! Returns the number of strings added to the message.
        int32               FindUnder(BMessage* message, const char* fieldName, const char* directoryPath,
                                      BList* fileList, BList* folderList);
        //! The smallest size of kTableSizes that is at least \a minSize, or 0 for more.
        static int32        OptimalSize(int32 minSize);

    protected:
        //! The entry of \a str; added if \a insert, see Insert().
        HashEntry*          LookUp(const char* str, bool insert, bool* wasFound = NULL, bool copyInput = true);
        //! The bucket of \a str.
        int32               Hash(const char* str) const;
        //! Empties the buckets.
        void                InitializeTable();
        //! Forgets \a element as the last added or found entry, before it is deleted.
        void                ResetCache(HashEntry* element);

        int32               m_tableSize,        //!< The number of buckets.
                            m_itemCount;        //!< The number of entries.

        HashEntry**         m_table,            //!< The buckets.
                  *m_lastAddedEntry,            //!< See LastAddedEntry().
                  *m_lastFoundEntry;            //!< The last entry Find() found.
};

#endif /* _HASH_TABLE_H */
