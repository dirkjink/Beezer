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

namespace beezer::details {

const char* const compression_level_label = "Compression level";
const char* const level0_label = "0 (none)";
const char* const level1_label = "1 (fastest)";
const char* const level2_label = "2";
const char* const level3_label = "3 (default)";
const char* const level4_label = "4";
const char* const level5_label = "5 (best)";

const char* const adding_label = "While adding";
const char* const disable_solid_ark_label = "Disable solid archive";
const char* const multimedia_compress_label = "Multimedia compression";
const char* const recovery_record_label = "Add recovery record";
const char* const recurse_label = "Recurse into folders";

const char* const extracting_label = "While extracting";
const char* const always_overwrite_label = "Always overwrite (default)";
const char* const no_overwrite_label = "Never overwrite existing files";
const char* const update_label = "Update files, create if needed";
const char* const freshen_label = "Freshen existing files, create none";

const char* const other_options_label = "Other options";
const char* const keep_broken_label = "Keep broken extracted files";
const char* const process_attributes_label = "Process attributes";

}  // namespace beezer::details
