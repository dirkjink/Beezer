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

#pragma once

#include <beezer/namespaces.hpp>

#include <Entry.h>
#include <List.h>
#include <libbeezer/newgui.hpp>
#include <libngui/messenger.hpp>
#include <libngui/window.hpp>

namespace beezer {
class Archiver;
}  // namespace beezer

namespace beezer_app {

// NewGUI port: the caller shows it and hands it to Looper::run(). The details
// are taken from the archiver when it is made (the archiver belongs to the
// caller's thread); the archive's entry is a copy.
class ArkInfoWindow : public Window {
 public:
  ArkInfoWindow(const Messenger& caller_window, Archiver* archiver,
                const BEntry* archive_entry);

  // Inherited hooks
  bool quit_requested() override;

  // Whether the archive was there to show (else the caller tells so)
  bool is_valid() const;

 private:
  // Private hooks
  void fill_details(Archiver* archiver);

  // Private members
  BEntry entry_;
  bool valid_{false};
  widgets::StatusBar* compress_ratio_bar_;
  widgets::Label *file_name_str_, *compressed_size_str_, *original_size_str_,
      *file_count_str_, *folder_count_str_, *total_count_str_, *type_str_,
      *path_str_, *created_str_, *modified_str_;
};

}  // namespace beezer_app
