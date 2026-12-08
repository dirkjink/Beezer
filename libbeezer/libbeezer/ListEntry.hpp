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

#ifndef _LIST_ENTRY_H
#define _LIST_ENTRY_H

#include <libbeezer/export.hpp>

#include <String.h>

#include <libngui/ColumnListView.hpp>
#include <libngui/ColumnTypes.hpp>

#include <ctime>
#include <memory>

#include <libbeezer/NewGUI.hpp>

// NewGUI port: a row of ngui::BColumnListView instead of an item of the
// ColumnListView of Be's days (CLVEasyItem). The fields are in the order of
// the columns that Archiver::HiddenColumns() counts: the name (with the
// icon), size, packed size, ratio, path, date, method and CRC. Folders have
// only the name. The hierarchy comes from the row a row is added below;
// level and expanded are kept for the window that adds them.

//! The height of a row of the archive's list.
const float           kListEntryHeight = 20.0f;

//! The fields of a ListEntry, in the order of the columns.
enum ListEntryField
{
    kNameField = 0,
    kSizeField,
    kPackedField,
    kRatioField,
    kPathField,
    kDateField,
    kMethodField,
    kCrcField
};


//! The name of a file or folder with its icon.
class LIBBEEZER_EXPORT ListEntryNameField : public BStringField
{
    public:
        //! The name \a name (NULL for "") with \a icon, shared with the archiver's other rows;
        //! \a folder for a folder, which the list sorts before the files.
        ListEntryNameField(const char* name, std::shared_ptr<const BBitmap> icon, bool folder = false);

        //! The icon, or NULL.
        const BBitmap*     Icon() const;
        //! Whether the name is a folder's.
        bool               IsFolder() const;

    private:
        std::shared_ptr<const BBitmap> m_icon;
        bool               m_folder;
};


/*!
	\brief A row of the archive's list: a file or a folder of the archive.

	Archiver::FillLists() makes one per file and folder; the window adds
	them to its BColumnListView below the row of their folder and owns them
	from then on. A folder (a "super item") shows only its name.
*/
class LIBBEEZER_EXPORT ListEntry : public BRow
{
    public:
        //! A row at depth \a level; \a superitem for a folder, \a expanded whether it starts
        //! open. The texts may be NULL; \a fullPath is the path in the archive, \a dirPath its
        //! folder, \a length and \a packed the sizes in bytes, \a timeValue the time of the
        //! last change.
        ListEntry(uint32 level, bool superitem, bool expanded, std::shared_ptr<const BBitmap> icon,
                  const char* name, const char* ratio, const char* dirPath, const char* method,
                  const char* crc, const char* fullPath, int64 length, int64 packed, time_t timeValue);

        //! Takes the sizes, ratio, date, method and CRC of \a newItem, a newer row of the same
        //! file; a folder's row changes nothing.
        void               Update(ListEntry* newItem);
        //! Whether the row is a folder's.
        bool               IsSuperItem() const;
        //! The depth in the folder tree, 0 at the top.
        uint32             OutlineLevel() const;
        //! Whether a folder's row starts open.
        bool               StartsExpanded() const;
        //! The name, the last component of the path.
        const char*        Name() const;

        BString            m_dirPath,   //!< The folder of the entry in the archive.
                           m_fullPath;  //!< The path in the archive.
        int64              m_length,    //!< The size in bytes.
                           m_packed;    //!< The packed size in bytes.
        int8               m_ratio;     //!< How much packing saved, in percent.
        bool               m_added;     //!< Whether the window has added the row to its list.
        time_t             m_timeValue; //!< The time of the last change.

    private:
        void               SetFileFields(const char* ratio, const char* dirPath, const char* method,
                                         const char* crc);

        uint32             m_level;
        bool               m_superItem,
                           m_expanded;
        BString            m_ratioStr,
                           m_methodStr,
                           m_crcStr;
};

#endif /* _LIST_ENTRY_H */
