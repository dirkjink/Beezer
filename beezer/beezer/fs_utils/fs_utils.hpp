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

#include <beezer/namespaces.hpp>

#include <SupportDefs.h>
#include <libbeezer/newgui.hpp>

class BEntry;
class BDirectory;
class BNode;
class BString;

namespace beezer_app {

status_t copy_directory(BEntry* src_dir, BDirectory* dest_dir,
                        BMessenger* progress, volatile bool* cancel);

status_t copy_file(BEntry* src, BDirectory* dest_dir, BMessenger* progress,
                   const volatile bool* cancel);

void get_directory_info(BEntry* src_dir, int32& file_count, int32& folder_count,
                        off_t& total_size, const volatile bool* cancel);

BString create_temp_directory(const char* prefix, BDirectory** created_dir,
                              bool create_now);

void copy_attributes(BNode* src_node, BNode* dest_node, void* buffer,
                     size_t buf_size);

void remove_directory(BDirectory* dir);

status_t split_file(BEntry* src, BDirectory* dest_dir, BMessenger* progress,
                    uint64 fragment_size, uint16 fragment_count,
                    const char* sep_string, BString& first_chunk_name,
                    const volatile bool* cancel);

}  // namespace beezer_app
