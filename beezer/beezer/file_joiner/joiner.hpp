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

#pragma once

#include <beezer/namespaces.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/newgui.hpp>

#include <string>
#include <vector>

class BNode;

namespace beezer_app {

// NewGUI port: the pieces of a split file ("name<separator>001" ...) and
// joining them.
status_t join_file(const char* first_chunk_path_str, const char* output_dir,
                   const char* separator, BMessenger* progress,
                   const volatile bool* cancel);
void join_copy_attributes(BNode* src_node, BNode* dest_node, void* buffer,
                          size_t buf_size);
void find_chunks(const char* first_chunk_path_str, const char* separator,
                 int32& file_count, off_t& total_size,
                 const volatile bool* cancel);
// The paths of the pieces from the first on, in order, and the name of the
// joined file
std::vector<std::string> chunk_paths(const char* first_chunk_path_str,
                                     const char* separator,
                                     BString* base_name = nullptr);

}  // namespace beezer_app
