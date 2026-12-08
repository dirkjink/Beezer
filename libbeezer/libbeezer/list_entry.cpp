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

#include <libngui/ColumnTypes.hpp>

#include <stdlib.h>

ListEntryNameField::ListEntryNameField(const char* name,
                                       std::shared_ptr<const BBitmap> icon,
                                       bool folder)
    : BStringField(name != NULL ? name : ""),
      m_icon(std::move(icon)),
      m_folder(folder) {}

bool ListEntryNameField::IsFolder() const { return m_folder; }

const BBitmap* ListEntryNameField::Icon() const { return m_icon.get(); }

ListEntry::ListEntry(uint32 level, bool superitem, bool expanded,
                     std::shared_ptr<const BBitmap> icon, const char* name,
                     const char* ratio, const char* dirPath, const char* method,
                     const char* crc, const char* fullPath, int64 length,
                     int64 packed, time_t timeValue)
    : BRow(kListEntryHeight),
      m_level(level),
      m_superItem(superitem),
      m_expanded(expanded) {
  SetField(
      std::make_unique<ListEntryNameField>(name, std::move(icon), superitem),
      kNameField);

  m_length = length;
  m_packed = packed;
  m_timeValue = timeValue;

  if (ratio) {
    m_ratio = (int8)atoi(ratio);
  } else {
    m_ratio = 0;
  }

  // Folders show only their name
  if (superitem == false) {
    SetFileFields(ratio, dirPath, method, crc);
  }

  m_dirPath = dirPath;
  m_fullPath = fullPath;
  m_added = false;
}

void ListEntry::SetFileFields(const char* ratio, const char* dirPath,
                              const char* method, const char* crc) {
  m_ratioStr = ratio;
  m_methodStr = method;
  m_crcStr = crc;

  SetField(std::make_unique<BSizeField>((uint64)(m_length > 0 ? m_length : 0)),
           kSizeField);
  SetField(std::make_unique<BSizeField>((uint64)(m_packed > 0 ? m_packed : 0)),
           kPackedField);
  SetField(std::make_unique<BStringField>(m_ratioStr.String()), kRatioField);
  SetField(std::make_unique<BStringField>(dirPath != NULL ? dirPath : ""),
           kPathField);
  SetField(std::make_unique<BDateField>(m_timeValue), kDateField);
  SetField(std::make_unique<BStringField>(m_methodStr.String()), kMethodField);
  SetField(std::make_unique<BStringField>(m_crcStr.String()), kCrcField);
}

void ListEntry::Update(ListEntry* newItem) {
  // Never ever replace file with folder
  if (newItem->IsSuperItem() == true) {
    return;
  }

  // Possible update fields: are size, packed, ratio, date, method, crc
  m_length = newItem->m_length;
  m_packed = newItem->m_packed;
  m_ratio = newItem->m_ratio;
  m_timeValue = newItem->m_timeValue;

  // Update UI
  SetFileFields(newItem->m_ratioStr.String(), m_dirPath.String(),
                newItem->m_methodStr.String(), newItem->m_crcStr.String());
}

bool ListEntry::IsSuperItem() const { return m_superItem; }

uint32 ListEntry::OutlineLevel() const { return m_level; }

bool ListEntry::StartsExpanded() const { return m_expanded; }

const char* ListEntry::Name() const {
  const BStringField* field =
      static_cast<const BStringField*>(GetField(kNameField));
  return field != NULL ? field->String().data() : "";
}
