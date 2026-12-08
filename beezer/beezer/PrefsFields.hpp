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

#ifndef _PREFS_FIELDS_H
#define _PREFS_FIELDS_H

// IMPORTANT NOTE:: Every time you add a new constant to this file,
// make sure it is NOT already defined by doing a text search. It
// would be extremely difficult to trace bugs arising from duplicate
// constants (as compilers can't pick them up)

const char* const kPfRecentPath = "pfRecent";  // Recentpaths

const char* const kPfOpen = "pfOpen";  // Extract
const char* const kPfClose = "pfClose";
const char* const kPfQuit = "pfQuit";
const char* const kPfDrag = "pfDrag";

const char* const kPfStoreUI = "pfStoreUI";  // State
const char* const kPfStoreArk = "pfStoreArk";
const char* const kPfRestoreUI = "pfRestoreUI";
const char* const kPfRestoreArk = "pfRestoreArk";

const char* const kPfSearchWnd = "pfSearchWnd";  // Windows
const char* const kPfSearchWndFrame = "pfSearchWndFrame";
const char* const kPfCommentWnd = "pfCommentWnd";
const char* const kPfCommentWndFrame = "pfCommentWndFrame";
const char* const kPfLogWnd = "pfLogWnd";
const char* const kPfLogWndFrame = "pfLogWndFrame";
const char* const kPfArkInfoWnd = "pfArkInfoWnd";
const char* const kPfArkInfoWndFrame = "pfArkInfoWndFrame";
const char* const kPfWelcomeWnd = "pfWelcomeWnd";
const char* const kPfWelcomeWndFrame = "pfWelcomeWndFrame";
const char* const kPfPrefsWnd = "pfPrefsWnd";
const char* const kPfPrefsWndFrame = "pfPrefsWndFrame";

const char* const kPfDefOpenPath = "pfDefOpenPath";  // Paths
const char* const kPfDefAddPath = "pfDefAddPath";
const char* const kPfDefExtractPath = "pfDefExtractPath";
const char* const kPfUseArkDir = "pfUseArkDir";
const char* const kPfFavPathsMsg = "pfFavPathsMsg";
const char* const kPfGenPath = "pfGenPath";

const char* const kPfShowPathInRecent = "pfShowPath";  // Recent
const char* const kPfNumRecentArk = "pfnArchives";
const char* const kPfNumRecentExt = "pfnExtracts";

const char* const kPfReplaceFiles = "pfReplace";  // Add
const char* const kPfWarnBeforeAdd = "pfWarn";
const char* const kPfWarnAmount = "pfWarnMB";
const char* const kPfSortAfterAdd = "pfSortAfterAdd";
const char* const kPfConfirmDropAdd = "pfConfirmDropAdd";

const char* const kPfFullLengthBars = "pfFullLengthBars";  // Interface
const char* const kPfActFore = "pfActFore";
const char* const kPfActBack = "pfActBack";
const char* const kPfColorIndex = "pfColIndex";

const char* const kPfPrefPanelIndex = "pfPanelIndex";  // Miscellaneous
const char* const kPfStartup = "pfStartupAction";
const char* const kPfWelcomeOnQuit = "pfWelcomeOnQuit";
const char* const kPfShowCommentOnOpen = "pfShowCommentOpen";
const char* const kPfMimeOnStartup = "pfRegMimeStartup";
const char* const kPfDefaultArk = "pfDefaultArk";

#endif /* _PREFS_FIELDS_H */
