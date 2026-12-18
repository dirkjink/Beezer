/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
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

#include <libbeezer/list_entry.hpp>

#include <SupportDefs.h>
#include <libngui/gfx/bitmap.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>

#include <cstdlib>
#include <ctime>
#include <memory>
#include <utility>

namespace beezer {

ListEntryNameField::ListEntryNameField(const char* name,
                                       std::shared_ptr<const gfx::Bitmap> icon,
                                       bool folder)
    : widgets::StringField(name != nullptr ? name : ""),
      icon_(std::move(icon)),
      folder_(folder) {}

bool ListEntryNameField::is_folder() const { return folder_; }

const gfx::Bitmap* ListEntryNameField::icon() const { return icon_.get(); }

ListEntry::ListEntry(uint32 level, bool superitem, bool expanded,
                     std::shared_ptr<const gfx::Bitmap> icon, const char* name,
                     const char* ratio, const char* directory,
                     const char* method, const char* crc, const char* full,
                     int64 length, int64 packed, time_t timestamp)
    : widgets::Row(list_entry_height),
      m_length(length),
      m_packed(packed),
      time_value(timestamp),
      level_(level),
      super_item_(superitem),
      expanded_(expanded) {
  (void)set_field(
      std::make_unique<ListEntryNameField>(name, std::move(icon), superitem),
      field_name);

  if (ratio != nullptr) {
    m_ratio = (int8)atoi(ratio);
  } else {
    m_ratio = 0;
  }

  // Folders show only their name
  if (!superitem) {
    set_file_fields(ratio, directory, method, crc);
  }

  dir_path = directory;
  full_path = full;
  m_added = false;
}

void ListEntry::set_file_fields(const char* ratio, const char* directory,
                                const char* method, const char* crc) {
  ratio_str_ = ratio;
  method_str_ = method;
  crc_str_ = crc;

  (void)set_field(std::make_unique<widgets::SizeField>(
                      (uint64)(m_length > 0 ? m_length : 0)),
                  field_size);
  (void)set_field(std::make_unique<widgets::SizeField>(
                      (uint64)(m_packed > 0 ? m_packed : 0)),
                  field_packed);
  (void)set_field(std::make_unique<widgets::StringField>(ratio_str_.String()),
                  field_ratio);
  (void)set_field(std::make_unique<widgets::StringField>(
                      directory != nullptr ? directory : ""),
                  field_path);
  (void)set_field(std::make_unique<widgets::DateField>(time_value), field_date);
  (void)set_field(std::make_unique<widgets::StringField>(method_str_.String()),
                  field_method);
  (void)set_field(std::make_unique<widgets::StringField>(crc_str_.String()),
                  field_crc);
}

void ListEntry::update(ListEntry* new_item) {
  // Never ever replace file with folder
  if (new_item->is_super_item()) {
    return;
  }

  // Possible update fields: are size, packed, ratio, date, method, crc
  m_length = new_item->m_length;
  m_packed = new_item->m_packed;
  m_ratio = new_item->m_ratio;
  time_value = new_item->time_value;

  // Update UI
  set_file_fields(new_item->ratio_str_.String(), dir_path.String(),
                  new_item->method_str_.String(), new_item->crc_str_.String());
}

bool ListEntry::is_super_item() const { return super_item_; }

uint32 ListEntry::outline_level() const { return level_; }

bool ListEntry::starts_expanded() const { return expanded_; }

const char* ListEntry::name() const {
  const auto* field =
      dynamic_cast<const widgets::StringField*>(get_field(field_name));
  return field != nullptr ? field->string().data() : "";
}

}  // namespace beezer
