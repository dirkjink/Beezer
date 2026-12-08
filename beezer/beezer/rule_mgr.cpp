/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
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

#include <beezer/rule_mgr.hpp>

#include <beezer/rule_defaults.hpp>

#include <Debug.h>
#include <File.h>
#include <List.h>
#include <NodeInfo.h>
#include <Path.h>
#include <String.h>
#include <libbeezer/newgui.hpp>
#include <libngui/MimeType.hpp>

#include <fstream>

namespace beezer_app {

MimeRule::MimeRule(const char* mime, const char* extension) {
  m_mime = mime;
  m_extension = extension;
}

int32 RuleMgr::m_run_count = 0;

RuleMgr::RuleMgr(BDirectory* rule_dir, const char* rule_file) {
  // You only need one instance per application
  if (atomic_add(&m_run_count, 1) != 0) {
    debugger("only one RuleMgr instance allowed/necessary");
  }
  rule_list_ = new BList(10L);

  BEntry rules_entry(rule_dir, rule_file);
  // If we can't find our rules file then create a default one
  if (!rules_entry.Exists()) {
    BFile default_rules_file(&rules_entry, B_WRITE_ONLY | B_CREATE_FILE);
    if (default_rules_file.InitCheck() != B_OK) {
      return;
    }

    default_rules_file.Write(default_rules, strlen(default_rules));
    default_rules_file.Unset();
  }

  read_rules(&rules_entry);
}

RuleMgr::~RuleMgr() {
  for (int32 i = 0; i < rule_list_->CountItems(); i++) {
    delete (MimeRule*)rule_list_->ItemAtFast(i);
  }
  delete rule_list_;
  atomic_add(&m_run_count, -1);
}

void RuleMgr::read_rules(BEntry* rules_entry) {
  const int32 len =
      B_MIME_TYPE_LENGTH +
      30;  // we don't care for extensions more than 30 characters long ;-P
  char buffer[len];
  BPath rule_path(rules_entry);

  std::fstream f(rule_path.Path(), std::ios::in);
  if (!f) {
    return;
  }

  while (!f.eof()) {
    f.getline(buffer, len, '\n');

    // skip comments and blank lines
    if (buffer[0] == '#' || buffer[0] == '\0') {
      continue;
    }

    BString temp_buf = buffer;
    BString mime, extension;
    int32 equal_index = temp_buf.FindFirst('=');
    int32 line_len = temp_buf.Length();

    if (equal_index > 0 && equal_index < line_len) {
      // abcd=defg           assume "abcd" is mimetype and "defg" is extension
      // 012345678
      // Segregate mime type into mime and extension strings
      temp_buf.CopyInto(mime, 0L, equal_index);
      temp_buf.CopyInto(extension, equal_index + 1, line_len - equal_index);
      rule_list_->AddItem(new MimeRule(mime.String(), extension.String()));
    }
  }

  f.close();
}

char* RuleMgr::validate_file_type(BPath* file_path) const {
  // NewGUI port: Haiku's version compared the file's type attribute with the
  // rules, corrected a wrong one with update_mime_info() and returned NULL when
  // the attribute was right (the caller then read it). On Linux files rarely
  // have a type attribute and there is no MIME database to ask; so the type
  // comes from, in this order: the first rule (in the order of the rules file,
  // as before) whose extension the name ends with, the type attribute if it is
  // a type one of the rules knows, the type NewGUI guesses from the name. The
  // type is always returned (new[]ed, the caller deletes it), NULL only if none
  // is found.
  BString file_name = file_path->Leaf();
  for (int32 i = 0; i < rule_list_->CountItems(); i++) {
    MimeRule* rule = (MimeRule*)rule_list_->ItemAtFast(i);
    int32 found_index = file_name.IFindLast(rule->m_extension.String());

    // xyz.zip           .zip
    // 0123457           0123
    //    (len7)           (len4)
    // Check if extension matches
    if (found_index > 0 &&
        found_index == file_name.Length() - rule->m_extension.Length()) {
      char* mime = new char[rule->m_mime.Length() + 1];
      strcpy(mime, rule->m_mime.String());
      return mime;
    }
  }

  // Like say a .zip named "test" without any extension but with correct mime
  char type[B_MIME_TYPE_LENGTH + 1];
  BNode node(file_path->Path());
  BNodeInfo node_info(&node);
  if (node_info.GetType(type) == B_OK) {
    for (int32 i = 0; i < rule_list_->CountItems(); i++) {
      MimeRule* rule = (MimeRule*)rule_list_->ItemAtFast(i);
      if (strcmp(rule->m_mime.String(), type) == 0) {
        char* mime = new char[B_MIME_TYPE_LENGTH + 1];
        strcpy(mime, type);
        return mime;
      }
    }
  }

  const BMimeType guessed = BMimeType::GuessMimeType(file_name.String());
  if (guessed.IsValid()) {
    const std::string& guessed_type = guessed.Type();
    char* mime = new char[guessed_type.size() + 1];
    strcpy(mime, guessed_type.c_str());
    return mime;
  }

  // If no mime-type or extension matched, return NULL
  return NULL;
}

}  // namespace beezer_app
