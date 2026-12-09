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

#include <libbeezer/archiver.hpp>

#include <array>

#include <stdio.h>

namespace beezer::details {

#define BZR_UNARK "unzip"
#define BZR_ARK "zip"
#define BZR_ZIPNOTE "zipnote"

class ZipArchiver : public Archiver {
 public:
  ZipArchiver();

  // Overridables
  void build_default_menu() override;

  // Abstract Implementations & overridables
  status_t open(entry_ref* ref, BMessage* file_list) override;
  status_t read_open(FILE* fp);

  static status_t read_extract(FILE* fp, BMessenger* progress,
                               const volatile bool* cancel);
  status_t extract(entry_ref* dir, BMessage* message, BMessenger* progress,
                   volatile bool* cancel) override;

  status_t test(char*& output_str, BMessenger* progress,
                volatile bool* cancel) override;
  static status_t read_test(FILE* fp, char*& output_str, BMessenger* progress,
                            const volatile bool* cancel);

  static status_t read_add(FILE* fp, BMessage* added_paths,
                           BMessenger* progress, const volatile bool* cancel);
  status_t add(bool create_mode, const char* relative_path, BMessage* message,
               BMessage* added_paths, BMessenger* progress,
               volatile bool* cancel) override;

  status_t create(BPath* archive_path, const char* rel_path,
                  BMessage* file_list, BMessage* added_paths,
                  BMessenger* progress, volatile bool* cancel) override;

  status_t delete_files(char*& output_str, BMessage* message,
                        BMessenger* progress, volatile bool* cancel) override;
  static status_t read_delete(FILE* fp, char*& output_str, BMessenger* progress,
                              const volatile bool* cancel);

  status_t get_comment(char*& comment_str) override;
  status_t set_comment(char* comment_str, const char* temp_dir_path) override;
  [[nodiscard]] bool supports_comment() const override;
  [[nodiscard]] bool supports_folder_entity() const override;

 private:
  std::array<char, B_PATH_NAME_LENGTH> unzip_path_{};
  std::array<char, B_PATH_NAME_LENGTH> zip_path_{};
  std::array<char, B_PATH_NAME_LENGTH> zipnote_path_{};
};

}  // namespace beezer::details
