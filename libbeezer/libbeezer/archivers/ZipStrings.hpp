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

#ifndef _ZIP_STRINGS_H
#define _ZIP_STRINGS_H

const char* const kCompressionLevel = "Compression level";
const char* const kLevel0 = "0 (none)";
const char* const kLevel1 = "1 (fastest)";
const char* const kLevel2 = "2";
const char* const kLevel3 = "3";
const char* const kLevel4 = "4";
const char* const kLevel5 = "5";
const char* const kLevel6 = "6";
const char* const kLevel7 = "7";
const char* const kLevel8 = "8";
const char* const kLevel9 = "9 (best, default)";

const char* const kAdding = "While adding";
const char* const kArchiveAttribs = "Add attributes";
const char* const kDirRecurse = "Recurse into folders";

const char* const kExtracting = "While extracting";
const char* const kDirExtract = "Extract folders";
const char* const kExtractAttribs = "Extract attributes";
const char* const kNoOverwrite = "Never overwrite existing files";
const char* const kUpdate = "Update files, create if needed";
const char* const kUpdateOnly = "Freshen existing files, create none";

#endif /* _ZIP_STRINGS_H */
