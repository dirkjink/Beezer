/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <libbeezer/export.hpp>
#include <libbeezer/newgui.hpp>

#include <String.h>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>

#include <ctime>
#include <memory>

namespace beezer {

// NewGUI port: a row of ngui::widgets::ColumnListView instead of an item of the
// ColumnListView of Be's days (CLVEasyItem). The fields are in the order of
// the columns that Archiver::HiddenColumns() counts: the name (with the
// icon), size, packed size, ratio, path, date, method and CRC. Folders have
// only the name. The hierarchy comes from the row a row is added below;
// level and expanded are kept for the window that adds them.

//! The height of a row of the archive's list.
const float list_entry_height = 20.0F;

//! The fields of a ListEntry, in the order of the columns.
enum ListEntryField {
  field_name = 0,
  field_size,
  field_packed,
  field_ratio,
  field_path,
  field_date,
  field_method,
  field_crc
};

//! The name of a file or folder with its icon.
class LIBBEEZER_EXPORT ListEntryNameField : public widgets::StringField {
 public:
  //! The name \a name (NULL for "") with \a icon, shared with the archiver's
  //! other rows;
  //! \a folder for a folder, which the list sorts before the files.
  ListEntryNameField(const char* name, std::shared_ptr<const gfx::Bitmap> icon,
                     bool folder = false);

  //! The icon, or NULL.
  [[nodiscard]] const gfx::Bitmap* icon() const;
  //! Whether the name is a folder's.
  [[nodiscard]] bool is_folder() const;

 private:
  std::shared_ptr<const gfx::Bitmap> icon_;
  bool folder_;
};

/*!
        \brief A row of the archive's list: a file or a folder of the archive.

        Archiver::FillLists() makes one per file and folder; the window adds
        them to its ColumnListView below the row of their folder and owns them
        from then on. A folder (a "super item") shows only its name.
*/
class LIBBEEZER_EXPORT ListEntry : public widgets::Row {
 public:
  //! A row at depth \a level; \a superitem for a folder, \a expanded whether it
  //! starts open. The texts may be NULL; \a fullPath is the path in the
  //! archive, \a dirPath its folder, \a length and \a packed the sizes in
  //! bytes, \a timeValue the time of the last change.
  ListEntry(uint32 level, bool superitem, bool expanded,
            std::shared_ptr<const gfx::Bitmap> icon, const char* name,
            const char* ratio, const char* directory, const char* method,
            const char* crc, const char* full, int64 length, int64 packed,
            time_t timestamp);

  //! Takes the sizes, ratio, date, method and CRC of \a newItem, a newer row of
  //! the same file; a folder's row changes nothing.
  void update(ListEntry* new_item);
  //! Whether the row is a folder's.
  [[nodiscard]] bool is_super_item() const;
  //! The depth in the folder tree, 0 at the top.
  [[nodiscard]] uint32 outline_level() const;
  //! Whether a folder's row starts open.
  [[nodiscard]] bool starts_expanded() const;
  //! The name, the last component of the path.
  [[nodiscard]] const char* name() const;

  BString dir_path,   //!< The folder of the entry in the archive.
      full_path;      //!< The path in the archive.
  int64 m_length,     //!< The size in bytes.
      m_packed;       //!< The packed size in bytes.
  int8 m_ratio;       //!< How much packing saved, in percent.
  bool m_added;       //!< Whether the window has added the row to its list.
  time_t time_value;  //!< The time of the last change.

 private:
  void set_file_fields(const char* ratio, const char* directory,
                       const char* method, const char* crc);

  uint32 level_;
  bool super_item_, expanded_;
  BString ratio_str_, method_str_, crc_str_;
};

}  // namespace beezer
