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

const float           kListEntryHeight = 20.0f;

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
        ListEntryNameField(const char* name, std::shared_ptr<const BBitmap> icon, bool folder = false);

        const BBitmap*     Icon() const;
        bool               IsFolder() const;

    private:
        std::shared_ptr<const BBitmap> m_icon;
        bool               m_folder;
};


class LIBBEEZER_EXPORT ListEntry : public BRow
{
    public:
        ListEntry(uint32 level, bool superitem, bool expanded, std::shared_ptr<const BBitmap> icon,
                  const char* name, const char* ratio, const char* dirPath, const char* method,
                  const char* crc, const char* fullPath, int64 length, int64 packed, time_t timeValue);

        // Public hooks
        void               Update(ListEntry* newItem);
        bool               IsSuperItem() const;
        uint32             OutlineLevel() const;
        bool               StartsExpanded() const;
        const char*        Name() const;

        // Public members
        BString            m_dirPath,
                           m_fullPath;
        int64              m_length,
                           m_packed;
        int8               m_ratio;
        bool               m_added;
        time_t             m_timeValue;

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
