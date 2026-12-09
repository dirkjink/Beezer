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

#include <Entry.h>
#include <String.h>

#include <optional>
#include <string>

namespace beezer {

/*!
        \file
        \brief Helpers for strings, paths and sizes, used by the archivers and
        the program.
*/

//! The MIME signature of Haiku's file manager Tracker.
const char* const tracker_signature = "application/x-vnd.Be-TRAK";

//! \a bytes as text with a binary unit ("1.50 MiB", "512 bytes"); "-" for a
//! negative size.
extern LIBBEEZER_EXPORT BString string_from_bytes(int64 bytes);
//! The number of \a what_char at the start of \a str.
extern LIBBEEZER_EXPORT int32 count_chars_in_front(const char* str,
                                                   char what_char);
//! The number of \a whatChar in \a buffer (the archivers count the slashes of a
//! path).
extern LIBBEEZER_EXPORT int32 last_occurrence(const char* buffer,
                                              char what_char);
//! The extension of \a file_name in lower case, without the dot, at most \a
//! ext_len characters; none if there is no dot among the last \a ext_len + 1
//! characters.
extern LIBBEEZER_EXPORT std::optional<std::string> extension(
    const char* file_name, int ext_len);
//! The folder of \a pathStr ("be/book" gives "be/", or "be" with \a
//! truncateSlash), "" at the top; malloc()ed, the caller frees it.
extern LIBBEEZER_EXPORT char* parent_path(const char* path_str,
                                          bool truncate_slash);
//! The part of \a path after its last slash; "" for a path that ends with one.
extern LIBBEEZER_EXPORT const char* leaf_from_path(const char* path);
//! The last component of \a path, a folder's too (then with its trailing
//! slash).
extern LIBBEEZER_EXPORT const char* final_path_component(const char* path);
//! \a str with "[" and "*" escaped, so that an archive program takes them
//! literally.
extern LIBBEEZER_EXPORT BString supress_wildcards(const char* str);
//! \a str with "[" escaped, "*" kept (arj deletes a whole folder with
//! "folder/*").
extern LIBBEEZER_EXPORT BString supress_wildcard_set(const char* str);

}  // namespace beezer
