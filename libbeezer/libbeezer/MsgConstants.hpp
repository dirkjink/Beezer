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

#ifndef _MSG_CONSTANTS_H
#define _MSG_CONSTANTS_H

#include <SupportDefs.h>

// Do NOT put constants that need to be used in Archiver here,
// Put only Beezer specific constants, for common ones that are used
// both by Beezer & Archiver (add-ons) use Shared.h

// IMPORTANT NOTE:: Every time you add a new constant to this file,
// make sure it is NOT already defined by doing a text search. It
// would be extremely difficult to trace bugs arising from duplicate
// constants (as compilers can't pick them up)

const char* const kSuperItem = "sitem";
const char* const kDynamic = "dynamic";
const char* const kSuperItemPath = "sitem_path";
const char* const kFiles = "files";
const char* const kFolders = "folders";
const char* const kSize = "size";
const char* const kCancel = "cancel_ptr";
const char* const kHidden = "hidden";
const char* const kBarHeight = "bar_height";
const char* const kTempPath = "tmp_path";
const char* const kLaunchDir = "launch_dir";
const char* const kCount = "count";
const char* const kRef = "ref";
const char* const kDirectoryRef = "dirref";
const char* const kRoot = "rootzoot";
const char* const kProgressMessenger = "progress_msgr";
const char* const kArchiverPtr = "archiver_ptr";
const char* const kCreateMode = "create_mode";
const char* const kAllFiles = "all_files";
const char* const kFileList = "file_list";
const char* const kResult = "result";
const char* const kProgressAction = "progress_action";
const char* const kPreparing = "preparing";
const char* const kWindowPtr = "window_ptr";
const char* const kStatusPtr = "status_ptr";
const char* const kWindowList = "window_list";
const char* const kClosingWindow = "closing_window";
const char* const kErroneousArchive = "erroneous_archive";
const char* const kErrorString = "error_string";
const char* const kTestResult = "test_result";
const char* const kTestPassed = "test_passed";
const char* const kText = "text";
const char* const kNewLine = "new_line";
const char* const kCapitalize = "capitalize";
const char* const kLeftTrim = "trim_leading";
const char* const kItemPointer = "item_pointer";
const char* const kContextMenuPoint = "context_point";
const char* const kExprType = "expr_type";
const char* const kExpr = "expr";
const char* const kInvertSelection = "invert_sel";
const char* const kIgnoreCase = "ignore_case";
const char* const kColumnPtr = "column_ptr";
const char* const kSearchField =
    "search_field";  // NewGUI port: in place of kColumnPtr
const char* const kAddToSelection = "add_to_sel";
const char* const kSearchSelection = "search_sel";
const char* const kPersistent = "persistent";
const char* const kWindowRect = "window_rect";
const char* const kCommentContent = "comment_content";
const char* const kFailOnNull = "fail_on_null";
const char* const kListItem = "list_item";
// NewGUI port: drag and drop; the folder of the archive files are dropped in
// ("" for the top) and the archive files are dragged out of
const char* const kDropFolder = "bzr:drop_folder";
const char* const kDragArchive = "bzr:drag_archive";
const char* const kBytes = "sel_bytes";
const char* const kArchivePath = "archive_path";

// Drag and drop constants
const char* const kFieldFull = "bzr:full";
const char* const kDropClipping = "bzr-will_magically_disappear";

// Save constant fields (as small as possible to reduce size while storing)
const char* const kToolBar = "tb";
const char* const kInfoBar = "ib";
const char* const kSplitter = "sp";
const char* const kSplitterState = "ss";
const char* const kWindowSize = "ws";
const char* const kFolding = "fd";
const char* const kListViewState = "ls";

const char* const kColumnWidth = "cw";
const char* const kColumnOrder = "co";
const char* const kSortKey = "sk";
const char* const kSortMode = "sm";

// Constant aliases -- used to not break backward compatibility but still
//                give proper meaning to the message fields
const char* const kLooperPtr = kWindowPtr;

const char* const kRecentSplitFile = "recent_split_file";
const char* const kRecentSplitDir = "recent_split_dir";

const uint32 M_ARK_TYPE_SELECTED = 'atsl', M_STOP_OPERATION = 'stop',
             M_REPLY = 'repl', M_ADD_ITEMS = 'adds', M_ADD_FOLDERS = 'adir',
             M_ADD_ITEMS_LIST = 'affl', M_ADD_FOLDERS_LIST = 'adfl',
             M_COPY_LISTS = 'cpyl', M_COUNT_COMPLETE = 'cocm',
             M_SKIPPED = 'skip',

             M_UPDATE_RECENT = 'udrc', M_BROADCAST_STATUS = 'brst',
             M_SWITCH_WINDOW = 'swwn', M_NOTIFY_STATUS = 'ntst',
             M_SEARCH = 'srch',

             M_FILE_NEW = 'flnw', M_FILE_OPEN = 'flop',
             M_FILE_OPEN_RECENT = 'flor', M_FILE_CLOSE = 'flcs',
             M_FILE_ARCHIVE_INFO = 'flai', M_FILE_PASSWORD = 'flpw',
             M_FILE_DELETE = 'fldl', M_FILE_HELP = 'flhl',
             M_FILE_ABOUT = 'flab', M_FILE_QUIT = 'flqt',

             M_EDIT_COPY = 'edcp', M_EDIT_SELECT_ALL = 'edsa',
             M_EDIT_SELECT_ALL_DIRS = 'edad', M_EDIT_SELECT_ALL_FILES = 'edsf',
             M_EDIT_DESELECT_ALL = 'edda', M_EDIT_DESELECT_ALL_DIRS = 'eddd',
             M_EDIT_DESELECT_ALL_FILES = 'eddf',
             M_EDIT_INVERT_SELECTION = 'edis', M_EDIT_EXPAND_ALL = 'edea',
             M_EDIT_EXPAND_SELECTED = 'edes', M_EDIT_COLLAPSE_ALL = 'edca',
             M_EDIT_COLLAPSE_SELECTED = 'edcs', M_EDIT_PREFERENCES = 'edpf',

             M_ACTIONS_EXTRACT = 'acxt', M_ACTIONS_EXTRACT_TO = 'actt',
             M_ACTIONS_EXTRACT_SELECTED = 'acxs', M_ACTIONS_VIEW = 'acvw',
             M_ACTIONS_OPEN_WITH = 'acow', M_ACTIONS_TEST = 'acta',
             M_ACTIONS_SEARCH_ARCHIVE = 'acfn', M_ACTIONS_DEEP_SEARCH = 'acds',
             M_ACTIONS_COMMENT = 'accm', M_ACTIONS_ADD = 'acad',
             M_ACTIONS_DELETE = 'acdl', M_ACTIONS_RENAME = 'acrn',
             M_ACTIONS_CREATE_FOLDER = 'acmk',

             M_TOOLS_LIST = 'tlls', M_TOOLS_FILE_SPLITTER = 'tlfs',
             M_CLOSE_FILE_SPLITTER = 'clsp', M_TOOLS_FILE_JOINER = 'tlfj',
             M_CLOSE_FILE_JOINER = 'clfj',

             M_TOGGLE_LOG = 'lgtg', M_TOGGLE_TOOLBAR = 'tgtb',
             M_TOGGLE_INFOBAR = 'tgib', M_TOGGLE_COLUMN_NAME = 'tgnm',
             M_TOGGLE_COLUMN_SIZE = 'tgsz', M_TOGGLE_COLUMN_PACKED = 'tgpc',
             M_TOGGLE_COLUMN_RATIO = 'tgrt', M_TOGGLE_COLUMN_PATH = 'tgpt',
             M_TOGGLE_COLUMN_DATE = 'tgdt', M_TOGGLE_COLUMN_METHOD = 'tgmt',
             M_TOGGLE_COLUMN_CRC = 'tgcc', M_SORT_COLUMN_NAME = 'srnm',
             M_SORT_COLUMN_SIZE = 'srsz', M_SORT_COLUMN_PACKED = 'srpc',
             M_SORT_COLUMN_RATIO = 'srrt', M_SORT_COLUMN_PATH = 'srpt',
             M_SORT_COLUMN_DATE = 'srdt', M_SORT_COLUMN_METHOD = 'srmt',
             M_SORT_COLUMN_CRC = 'srcc', M_SORT_NONE = 'sorn',
             M_SORT_ASCENDING = 'sora', M_SORT_DESCENDING = 'sord',

             M_SAVE_AS_DEFAULT = 'sadf', M_SAVE_ARK_AS_DEFAULT = 'saad',
             M_SAVE_TO_ARCHIVE = 'stoa', M_SAVE_ARK_TO_ARCHIVE = 'sata',

             M_SELECTION_CHANGED = 'slch', M_TOOLBAR_TOGGLED = 'tbtg',
             M_INFOBAR_TOGGLED = 'ibtg',

             M_UNREG_WINDOW = 'unrw', M_OPEN_REQUESTED = 'oprq',
             M_OPEN_PART_TWO = 'opp2', M_CREATE_REQUESTED = 'crrq',
             M_ENTER = 'entr', M_GOT_FOCUS = 'gotf', M_CONTEXT_MENU = 'cntx',
             M_OPEN_FINISHED = 'opfn', M_EXTRACT_TO = 'exto',
             M_EXTRACT_DONE = 'exdo', M_ADD = 'addd', M_READY_TO_ADD = 'rdta',
             M_ADD_DONE = 'addn', M_EXTRACT_SELECTED_TO = 'exst',
             M_DELETE_SELECTED = 'dlst', M_DELETE_DONE = 'dldn',
             M_UPDATE_PROGRESS = 'upst', M_CLOSE = 'cls!',
             M_EXTRACT_DIR_INIT_ERROR = 'exir',
             M_ARCHIVE_PATH_INIT_ERROR = 'apir', M_TEST_DONE = 'tsdn',

             M_CONTEXT_COPY = 'cxcp', M_CONTEXT_SELECT = 'cxsl',
             M_CONTEXT_DESELECT = 'cxds',

             M_LOG_CONTEXT_CLEAR = 'lccl', M_LOG_CONTEXT_COPY = 'lccp',
             M_LOG_CONTEXT_SAVE = 'lcsv',

             M_SAVE_COMMENT = 'svcm',

             M_DROP_MESSAGE = 'drmg', M_RECENT_ITEM = 'rick',
             M_RECENT_EXTRACT_ITEM = 'reim',

             M_RECENT_SPLIT_FILE = 'rcsf', M_RECENT_SPLIT_DIR = 'rcsd',

             M_SELECTION_ADDED = 'sela', M_REGISTER_TYPES = 'regt',

             M_UPDATE_INTERFACE = 'upif',

             M_ADDON_HELP = 'ahlp', M_ADDON_CREATE = 'adca',

             M_PREFS_HELP = 'pffh';

#endif /* _MSG_CONSTANTS_H */
