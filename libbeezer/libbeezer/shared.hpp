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

// IMPORTANT NOTE:: Every time you add a new constant to this file, make sure
// its code is NOT already used by another one: the compiler finds a name
// defined twice, but not a code used twice.

// The status codes of the archivers and of Beezer's operations (status_t)

//! The operation was canceled (file joiner and splitter).
constexpr status_t bzr_cancel = 'acna';
//! The format cannot do the operation, such as tar testing an archive.
constexpr status_t bzr_not_supported = 'anso';
//! The operation succeeded.
constexpr status_t bzr_done = 'aard';
//! The operation failed.
constexpr status_t bzr_error = 'aerr';
//! A program the format needs is not installed (Archiver::init_check()).
constexpr status_t bzr_binary_missing = 'axnf';
//! A program for one of the format's extras is not installed, such as zipnote
//! for comments (Archiver::init_check()).
constexpr status_t bzr_optional_binary_missing = 'obfm';
//! The program wrote errors or warnings; Archiver::error_message() holds them.
constexpr status_t bzr_errstream_found = 'errf';
//! The request could not be read, such as a path field holding no paths.
constexpr status_t bzr_unknown = 'eruk';
//! The archive needs a password, or the one given is wrong.
constexpr status_t bzr_password_error = 'pwer';
//! The folder to extract into does not exist.
constexpr status_t bzr_extract_dir_init_error = 'edie';
//! The archive does not exist (any more).
constexpr status_t bzr_archive_path_init_error = 'apie';
//! The user canceled the archiver's operation.
constexpr status_t bzr_cancel_archiver = 'cana';

//! The message an operation sends its BMessenger for each file, with the
//! file's name in "text" and the step of the progress in "delta"; it waits for
//! the reply.
constexpr uint32 bzr_update_progress = 'upda';
//! The message of the items of an archiver's settings menu.
constexpr uint32 bzr_menuitem_selected = 'amis';
//! The message that asks Beezer to make an archive of the files in "paths"
//! (Haiku's Tracker add-on sent it).
constexpr uint32 msg_launch_tracker_addon = 'ltad';

/*! The field of a message that holds a path. */
const char* const path_field = "path";
/*! The most pieces the file splitter cuts a file into. */
const int64 max_fragment_count = 32767;

/*! Beezer's application signature, as Haiku's version had it. */
constexpr const char* app_signature = "application/x-vnd.Ram-Beezer";

}  // namespace beezer
