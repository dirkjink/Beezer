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

namespace beezer_app {

// IMPORTANT NOTE:: Every time you add a new constant to this file,
// make sure it is NOT already defined by doing a text search. It
// would be extremely difficult to trace bugs arising from duplicate
// constants (as compilers can't pick them up)

const char* const pf_recent_path = "pfRecent";  // Recentpaths

const char* const pf_open = "pfOpen";  // Extract
const char* const pf_close = "pfClose";
const char* const pf_quit = "pfQuit";
const char* const pf_drag = "pfDrag";

const char* const pf_store_ui = "pfStoreUI";  // State
const char* const pf_store_ark = "pfStoreArk";
const char* const pf_restore_ui = "pfRestoreUI";
const char* const pf_restore_ark = "pfRestoreArk";

const char* const pf_search_wnd = "pfSearchWnd";  // Windows
const char* const pf_search_wnd_frame = "pfSearchWndFrame";
const char* const pf_comment_wnd = "pfCommentWnd";
const char* const pf_comment_wnd_frame = "pfCommentWndFrame";
const char* const pf_log_wnd = "pfLogWnd";
const char* const pf_log_wnd_frame = "pfLogWndFrame";
const char* const pf_ark_info_wnd = "pfArkInfoWnd";
const char* const pf_ark_info_wnd_frame = "pfArkInfoWndFrame";
const char* const pf_welcome_wnd = "pfWelcomeWnd";
const char* const pf_welcome_wnd_frame = "pfWelcomeWndFrame";
const char* const pf_prefs_wnd = "pfPrefsWnd";
const char* const pf_prefs_wnd_frame = "pfPrefsWndFrame";

const char* const pf_def_open_path = "pfDefOpenPath";  // Paths
const char* const pf_def_add_path = "pfDefAddPath";
const char* const pf_def_extract_path = "pfDefExtractPath";
const char* const pf_use_ark_dir = "pfUseArkDir";
const char* const pf_fav_paths_msg = "pfFavPathsMsg";
const char* const pf_gen_path = "pfGenPath";

const char* const pf_show_path_in_recent = "pfShowPath";  // Recent
const char* const pf_num_recent_ark = "pfnArchives";
const char* const pf_num_recent_ext = "pfnExtracts";

const char* const pf_replace_files = "pfReplace";  // Add
const char* const pf_warn_before_add = "pfWarn";
const char* const pf_warn_amount = "pfWarnMB";
const char* const pf_sort_after_add = "pfSortAfterAdd";
const char* const pf_confirm_drop_add = "pfConfirmDropAdd";

const char* const pf_full_length_bars = "pfFullLengthBars";  // Interface
const char* const pf_act_fore = "pfActFore";
const char* const pf_act_back = "pfActBack";
const char* const pf_color_index = "pfColIndex";

const char* const pf_pref_panel_index = "pfPanelIndex";  // Miscellaneous
const char* const pf_startup = "pfStartupAction";
const char* const pf_welcome_on_quit = "pfWelcomeOnQuit";
const char* const pf_show_comment_on_open = "pfShowCommentOpen";
const char* const pf_mime_on_startup = "pfRegMimeStartup";
const char* const pf_default_ark = "pfDefaultArk";

}  // namespace beezer_app
