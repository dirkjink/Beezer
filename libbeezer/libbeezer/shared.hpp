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

#include <SupportDefs.h>

namespace beezer {

// IMPORTANT NOTE:: Every time you add a new constant to this file,
// make sure it is NOT already defined by doing a text search. It
// would be extremely difficult to trace bugs arising from duplicate
// constants (as compilers can't pick them up)

constexpr status_t bzr_cancel = 'acna';
constexpr status_t bzr_not_supported = 'anso';
constexpr status_t bzr_done = 'aard';
constexpr status_t bzr_error = 'aerr';
constexpr status_t bzr_binary_missing = 'axnf';
constexpr status_t bzr_optional_binary_missing = 'obfm';
constexpr status_t bzr_errstream_found = 'errf';
constexpr status_t bzr_unknown = 'eruk';
constexpr status_t bzr_password_error = 'pwer';

constexpr status_t bzr_extract_dir_init_error = 'edie';
constexpr status_t bzr_archive_path_init_error = 'apie';
constexpr status_t bzr_cancel_archiver = 'cana';
constexpr uint32 bzr_update_progress = 'upda';

constexpr uint32 bzr_menuitem_selected = 'amis';

constexpr uint32 msg_launch_tracker_addon = 'ltad';

/*! The field of a message that holds a path. */
const char* const path_field = "path";
/*! The most pieces the file splitter cuts a file into. */
const int64 max_fragment_count = 32767;

constexpr const char* app_signature = "application/x-vnd.Ram-Beezer";

}  // namespace beezer
