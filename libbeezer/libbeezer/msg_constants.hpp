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

// Do NOT put constants that need to be used in Archiver here,
// Put only Beezer specific constants, for common ones that are used
// both by Beezer & Archiver (add-ons) use Shared.h

// IMPORTANT NOTE:: Every time you add a new constant to this file,
// make sure it is NOT already defined by doing a text search. It
// would be extremely difficult to trace bugs arising from duplicate
// constants (as compilers can't pick them up)

///@{
/*! The names of the fields of Beezer's messages (one documentation for
    the group: DOXYGEN_DISTRIBUTE_GROUP_DOC). */
const char* const super_item_field = "sitem";
const char* const dynamic_field = "dynamic";
const char* const super_item_path_field = "sitem_path";
const char* const files_field = "files";
const char* const folders_field = "folders";
const char* const size_field = "size";
const char* const cancel_field = "cancel_ptr";
const char* const hidden_field = "hidden";
const char* const bar_height_field = "bar_height";
const char* const temp_path_field = "tmp_path";
const char* const launch_dir_field = "launch_dir";
const char* const count_field = "count";
const char* const ref_field = "ref";
const char* const directory_ref_field = "dirref";
const char* const root_field = "rootzoot";
const char* const progress_messenger_field = "progress_msgr";
const char* const archiver_ptr_field = "archiver_ptr";
const char* const create_mode_field = "create_mode";
const char* const all_files_field = "all_files";
const char* const file_list_field = "file_list";
const char* const result_field = "result";
const char* const progress_action_field = "progress_action";
const char* const preparing_field = "preparing";
const char* const window_ptr_field = "window_ptr";
const char* const status_ptr_field = "status_ptr";
const char* const window_list_field = "window_list";
const char* const closing_window_field = "closing_window";
const char* const erroneous_archive_field = "erroneous_archive";
const char* const error_string_field = "error_string";
const char* const test_result_field = "test_result";
const char* const test_passed_field = "test_passed";
const char* const text_field = "text";
const char* const new_line_field = "new_line";
const char* const capitalize_field = "capitalize";
const char* const left_trim_field = "trim_leading";
const char* const item_pointer_field = "item_pointer";
const char* const context_menu_point_field = "context_point";
const char* const expr_type_field = "expr_type";
const char* const expr_field = "expr";
const char* const invert_selection_field = "invert_sel";
const char* const ignore_case_field = "ignore_case";
const char* const column_ptr_field = "column_ptr";
const char* const search_field_field =
    "search_field";  // NewGUI port: in place of kColumnPtr
const char* const add_to_selection_field = "add_to_sel";
const char* const search_selection_field = "search_sel";
const char* const persistent_field = "persistent";
const char* const window_rect_field = "window_rect";
const char* const comment_content_field = "comment_content";
const char* const fail_on_null_field = "fail_on_null";
const char* const list_item_field = "list_item";
// NewGUI port: drag and drop; the folder of the archive files are dropped in
// ("" for the top) and the archive files are dragged out of
const char* const drop_folder_field = "bzr:drop_folder";
const char* const drag_archive_field = "bzr:drag_archive";
const char* const bytes_field = "sel_bytes";
const char* const archive_path_field = "archive_path";

// Drag and drop constants
const char* const field_full_field = "bzr:full";
const char* const drop_clipping_field = "bzr-will_magically_disappear";

// Save constant fields (as small as possible to reduce size while storing)
const char* const tool_bar_field = "tb";
const char* const info_bar_field = "ib";
const char* const splitter_field = "sp";
const char* const splitter_state_field = "ss";
const char* const window_size_field = "ws";
const char* const folding_field = "fd";
const char* const list_view_state_field = "ls";

const char* const column_width_field = "cw";
const char* const column_order_field = "co";
const char* const sort_key_field = "sk";
const char* const sort_mode_field = "sm";

// Constant aliases -- used to not break backward compatibility but still
//                give proper meaning to the message fields
const char* const looper_ptr_field = window_ptr_field;

const char* const recent_split_file_field = "recent_split_file";
const char* const recent_split_dir_field = "recent_split_dir";

///@}

///@{
/*! The what codes of Beezer's messages. */
const uint32 msg_ark_type_selected = 'atsl', msg_stop_operation = 'stop',
             msg_reply = 'repl', msg_add_items = 'adds',
             msg_add_folders = 'adir', msg_add_items_list = 'affl',
             msg_add_folders_list = 'adfl', msg_copy_lists = 'cpyl',
             msg_count_complete = 'cocm', msg_skipped = 'skip',

             msg_update_recent = 'udrc', msg_broadcast_status = 'brst',
             msg_switch_window = 'swwn', msg_notify_status = 'ntst',
             msg_search = 'srch',

             msg_file_new = 'flnw', msg_file_open = 'flop',
             msg_file_open_recent = 'flor', msg_file_close = 'flcs',
             msg_file_archive_info = 'flai', msg_file_password = 'flpw',
             msg_file_delete = 'fldl', msg_file_help = 'flhl',
             msg_file_about = 'flab', msg_file_quit = 'flqt',

             msg_edit_copy = 'edcp', msg_edit_select_all = 'edsa',
             msg_edit_select_all_dirs = 'edad',
             msg_edit_select_all_files = 'edsf', msg_edit_deselect_all = 'edda',
             msg_edit_deselect_all_dirs = 'eddd',
             msg_edit_deselect_all_files = 'eddf',
             msg_edit_invert_selection = 'edis', msg_edit_expand_all = 'edea',
             msg_edit_expand_selected = 'edes', msg_edit_collapse_all = 'edca',
             msg_edit_collapse_selected = 'edcs', msg_edit_preferences = 'edpf',

             msg_actions_extract = 'acxt', msg_actions_extract_to = 'actt',
             msg_actions_extract_selected = 'acxs', msg_actions_view = 'acvw',
             msg_actions_open_with = 'acow', msg_actions_test = 'acta',
             msg_actions_search_archive = 'acfn',
             msg_actions_deep_search = 'acds', msg_actions_comment = 'accm',
             msg_actions_add = 'acad', msg_actions_delete = 'acdl',
             msg_actions_rename = 'acrn', msg_actions_create_folder = 'acmk',

             msg_tools_list = 'tlls', msg_tools_file_splitter = 'tlfs',
             msg_close_file_splitter = 'clsp', msg_tools_file_joiner = 'tlfj',
             msg_close_file_joiner = 'clfj',

             msg_toggle_log = 'lgtg', msg_toggle_toolbar = 'tgtb',
             msg_toggle_infobar = 'tgib', msg_toggle_column_name = 'tgnm',
             msg_toggle_column_size = 'tgsz', msg_toggle_column_packed = 'tgpc',
             msg_toggle_column_ratio = 'tgrt', msg_toggle_column_path = 'tgpt',
             msg_toggle_column_date = 'tgdt', msg_toggle_column_method = 'tgmt',
             msg_toggle_column_crc = 'tgcc', msg_sort_column_name = 'srnm',
             msg_sort_column_size = 'srsz', msg_sort_column_packed = 'srpc',
             msg_sort_column_ratio = 'srrt', msg_sort_column_path = 'srpt',
             msg_sort_column_date = 'srdt', msg_sort_column_method = 'srmt',
             msg_sort_column_crc = 'srcc', msg_sort_none = 'sorn',
             msg_sort_ascending = 'sora', msg_sort_descending = 'sord',

             msg_save_as_default = 'sadf', msg_save_ark_as_default = 'saad',
             msg_save_to_archive = 'stoa', msg_save_ark_to_archive = 'sata',

             msg_selection_changed = 'slch', msg_toolbar_toggled = 'tbtg',
             msg_infobar_toggled = 'ibtg',

             msg_unreg_window = 'unrw', msg_open_requested = 'oprq',
             msg_open_part_two = 'opp2', msg_create_requested = 'crrq',
             msg_enter = 'entr', msg_got_focus = 'gotf',
             msg_context_menu = 'cntx', msg_open_finished = 'opfn',
             msg_extract_to = 'exto', msg_extract_done = 'exdo',
             msg_add = 'addd', msg_ready_to_add = 'rdta', msg_add_done = 'addn',
             msg_extract_selected_to = 'exst', msg_delete_selected = 'dlst',
             msg_delete_done = 'dldn', msg_update_progress = 'upst',
             msg_close = 'cls!', msg_extract_dir_init_error = 'exir',
             msg_archive_path_init_error = 'apir', msg_test_done = 'tsdn',

             msg_context_copy = 'cxcp', msg_context_select = 'cxsl',
             msg_context_deselect = 'cxds',

             msg_log_context_clear = 'lccl', msg_log_context_copy = 'lccp',
             msg_log_context_save = 'lcsv',

             msg_save_comment = 'svcm',

             msg_drop_message = 'drmg', msg_recent_item = 'rick',
             msg_recent_extract_item = 'reim',

             msg_recent_split_file = 'rcsf', msg_recent_split_dir = 'rcsd',

             msg_selection_added = 'sela', msg_register_types = 'regt',

             msg_update_interface = 'upif',

             msg_addon_help = 'ahlp', msg_addon_create = 'adca',

             msg_prefs_help = 'pffh';

///@}

}  // namespace beezer
