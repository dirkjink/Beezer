# The program Beezer: its windows on NewGUI and main(), the archivers from
# libbeezer.
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
        "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()
project(beezer VERSION 0.9.9
    DESCRIPTION "Archive manager, ported from Haiku to NewGUI"
    HOMEPAGE_URL "https://github.com/dirkjink/Beezer"
    LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
option(BEEZER_BUILD_TESTS "Build beezer's unit and functional tests" ${PROJECT_IS_TOP_LEVEL})

# In a workspace build the targets come from the sibling packages and the
# submodule; standalone they are found as installed packages. Same names in
# both cases.
if(NOT TARGET beezer::beezer)
    find_package(libbeezer 0.9 CONFIG REQUIRED)
endif()
if(NOT TARGET ngui::sdl3)
    find_package(libngui CONFIG REQUIRED)
endif()
find_package(PNG REQUIRED)

# What the program brings along from the workspace: NewGUI's icons and the
# licenses of everything built in (cmake/BeezerInstall.cmake). Standalone,
# the package still lives in the workspace's source tree.
set(BEEZER_WORKSPACE_DIR "${PROJECT_SOURCE_DIR}/.." CACHE PATH
    "The workspace root: NewGUI's submodule and the licenses")
set(beezer_newgui_dir "${BEEZER_WORKSPACE_DIR}/external/NewGUI")

# Everything except main() goes into an object library, so unit tests can link
# the program's internals without a second compilation.
add_library(beezer_objects OBJECT)
target_sources(beezer_objects
    PRIVATE
        beezer/about_window.cpp
        beezer/add_on_window.cpp
        beezer/archiver_mgr.cpp
        beezer/ark_info_window.cpp
        beezer/barber_pole.cpp
        beezer/beezer.cpp
        beezer/beezer_list_view.cpp
        beezer/beezer_string_view.cpp
        beezer/bevel_view.cpp
        beezer/bitmap_menu_item.cpp
        beezer/bitmap_pool.cpp
        beezer/comment_window.cpp
        beezer/fs_utils/fs_utils.cpp
        beezer/file_joiner/file_joiner_window.cpp
        beezer/file_joiner/joiner.cpp
        beezer/file_splitter/file_splitter_window.cpp
        beezer/image_button.cpp
        beezer/image_loader.cpp
        beezer/info_bar.cpp
        beezer/input_alert.cpp
        beezer/lang_strings.cpp
        beezer/local_utils.cpp
        beezer/log_text_view.cpp
        beezer/log_window.cpp
        beezer/main_menu.cpp
        beezer/main_window.cpp
        beezer/preferences.cpp
        beezer/prefs_list_item.cpp
        beezer/prefs_view.cpp
        beezer/prefs_view_add.cpp
        beezer/prefs_view_extract.cpp
        beezer/prefs_view_interface.cpp
        beezer/prefs_view_misc.cpp
        beezer/prefs_view_paths.cpp
        beezer/prefs_view_recent.cpp
        beezer/prefs_view_state.cpp
        beezer/prefs_view_windows.cpp
        beezer/prefs_window.cpp
        beezer/progress_window.cpp
        beezer/recent_mgr.cpp
        beezer/RegExString/RegExString.cpp
        beezer/RegExString/RegExp.cpp
        beezer/rule_mgr.cpp
        beezer/search_window.cpp
        beezer/select_dir_panel.cpp
        beezer/startup_window.cpp
        beezer/static_bitmap_view.cpp
        beezer/status_window.cpp
        beezer/tool_bar.cpp
        beezer/tools_menu.cpp
        beezer/window_mgr.cpp
    PUBLIC FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}
        FILES
            beezer/about_window.hpp
            beezer/add_on_window.hpp
            beezer/app_constants.hpp
            beezer/archiver_mgr.hpp
            beezer/ark_info_window.hpp
            beezer/barber_pole.hpp
            beezer/beezer.hpp
            beezer/beezer_list_view.hpp
            beezer/beezer_string_view.hpp
            beezer/bevel_view.hpp
            beezer/bitmap_menu_item.hpp
            beezer/bitmap_pool.hpp
            beezer/comment_window.hpp
            beezer/draw_utils.hpp
            beezer/fs_utils/fs_utils.hpp
            beezer/file_joiner/file_joiner_window.hpp
            beezer/file_joiner/joiner.hpp
            beezer/file_splitter/file_splitter_window.hpp
            beezer/image_button.hpp
            beezer/image_loader.hpp
            beezer/info_bar.hpp
            beezer/input_alert.hpp
            beezer/lang_strings.hpp
            beezer/local_utils.hpp
            beezer/log_text_view.hpp
            beezer/log_window.hpp
            beezer/main_menu.hpp
            beezer/main_window.hpp
            beezer/preferences.hpp
            beezer/prefs_fields.hpp
            beezer/prefs_list_item.hpp
            beezer/prefs_view.hpp
            beezer/prefs_view_add.hpp
            beezer/prefs_view_extract.hpp
            beezer/prefs_view_interface.hpp
            beezer/prefs_view_misc.hpp
            beezer/prefs_view_paths.hpp
            beezer/prefs_view_recent.hpp
            beezer/prefs_view_state.hpp
            beezer/prefs_view_windows.hpp
            beezer/prefs_window.hpp
            beezer/progress_window.hpp
            beezer/recent_mgr.hpp
            beezer/RegExString/RegExString.hpp
            beezer/RegExString/RegExp.hpp
            beezer/rule_defaults.hpp
            beezer/rule_mgr.hpp
            beezer/search_window.hpp
            beezer/select_dir_panel.hpp
            beezer/startup_window.hpp
            beezer/static_bitmap_view.hpp
            beezer/status_window.hpp
            beezer/tool_bar.hpp
            beezer/tools_menu.hpp
            beezer/ui_constants.hpp
            beezer/window_mgr.hpp)

# Open Tracker's regular expressions (beezer/RegExString, its own license):
# foreign code like Haiku's in libhaiku_kits, so clang-tidy skips it and it
# builds without -Wconversion, as Open Tracker does (CONVENTION.md, section
# "Beezer").
set_source_files_properties(beezer/RegExString/RegExString.cpp beezer/RegExString/RegExp.cpp
    PROPERTIES SKIP_LINTING ON
    COMPILE_OPTIONS -Wno-conversion)

target_compile_features(beezer_objects PUBLIC cxx_std_23)
target_link_libraries(beezer_objects
    PUBLIC
        beezer::beezer
        ngui::ngui
        ngui::svg
    PRIVATE
        PNG::PNG)

# The ID the desktop knows Beezer by: the names of its desktop file, AppStream
# metadata and icon (data/desktop), and its windows' and notifications'
# (Beezer::Beezer(), set_app_metadata())
set(BEEZER_APP_ID "io.github.dirkjink.Beezer")
target_compile_definitions(beezer_objects PUBLIC BEEZER_APP_ID="${BEEZER_APP_ID}")
# The build date of the about window; string(TIMESTAMP) follows
# SOURCE_DATE_EPOCH, so a reproducible build has the date of its sources
string(TIMESTAMP beezer_build_date "%Y-%m-%d" UTC)
set_property(SOURCE beezer/beezer.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS BEEZER_BUILD_DATE="${beezer_build_date}")
# The version of the about window is the program's
target_compile_definitions(beezer_objects PUBLIC BEEZER_VERSION="${PROJECT_VERSION}")

# The program. Beside it in the build tree: Beezer's icons (icons/beezer),
# Haiku's icons that NewGUI does not build in (icons/haiku) and Beezer's
# pictures (images), where BitmapPool and ImageLoader look for them, and the
# manual (docs), which Help opens. An installation puts them in share/beezer
# (cmake/BeezerInstall.cmake).
add_executable(beezer beezer/main.cpp)
target_link_libraries(beezer
    PRIVATE
        beezer_objects
        ngui::sdl3
        ngui::skia
        ngui::svg
        ngui::text)
add_custom_command(TARGET beezer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/data/icons/beezer" "$<TARGET_FILE_DIR:beezer>/icons/beezer"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${beezer_newgui_dir}/libngui/data/icons/haiku/svg" "$<TARGET_FILE_DIR:beezer>/icons/haiku"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/data/images" "$<TARGET_FILE_DIR:beezer>/images"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/data/docs" "$<TARGET_FILE_DIR:beezer>/docs"
    VERBATIM)

include(cmake/BeezerInstall.cmake)

# --- Tests ----------------------------------------------------------------------------
# Unit tests (*.test.cpp next to the code), one GoogleTest executable each,
# with the main of NewGUI's test kit, which drives the windows headless. The
# shared helpers are in beezer/private/. Snapshots: the references are
# checked in under tests/snapshots/, failed comparisons leave their HTML
# reports in <build>/snapshot-report (a CI artifact).
if(BUILD_TESTING AND BEEZER_BUILD_TESTS)
    find_package(GTest CONFIG REQUIRED)
    include(GoogleTest)

    add_library(beezer_test_support STATIC beezer/private/ui_test.cpp)
    target_link_libraries(beezer_test_support PUBLIC
        beezer_objects
        ngui::skia
        ngui::svg
        ngui::text
        ngui::testkit_main)
    # Beezer's icons and pictures and Haiku's icons, from the source trees
    target_compile_definitions(beezer_test_support PUBLIC
        BEEZER_ICONS_DIR="${PROJECT_SOURCE_DIR}/data/icons/beezer"
        BEEZER_IMAGES_DIR="${PROJECT_SOURCE_DIR}/data/images"
        BEEZER_HAIKU_ICONS_DIR="${beezer_newgui_dir}/libngui/data/icons/haiku/svg")

    set(beezer_snapshot_arguments
        "--snapshot-dir=${PROJECT_SOURCE_DIR}/tests/snapshots"
        "--snapshot-report-dir=${CMAKE_BINARY_DIR}/snapshot-report")
    # A deadlock between Beezer and an archive program ends the test, not
    # the run.
    set(beezer_test_timeout 120)

    # beezer_add_unit_test(<source>): <source> is relative to the package root.
    # beezer/main_window.test.cpp -> target beezer.main_window.test
    function(beezer_add_unit_test source)
        string(REGEX REPLACE "\\.cpp$" "" test_name "${source}")
        string(REPLACE "/" "." test_name "${test_name}")
        add_executable(${test_name} ${source})
        target_link_libraries(${test_name} PRIVATE beezer_test_support)
        gtest_discover_tests(${test_name}
            DISCOVERY_MODE PRE_TEST
            EXTRA_ARGS ${beezer_snapshot_arguments}
            PROPERTIES TIMEOUT ${beezer_test_timeout})
    endfunction()

    beezer_add_unit_test(beezer/about_window.test.cpp)
    beezer_add_unit_test(beezer/add_on_window.test.cpp)
    beezer_add_unit_test(beezer/beezer.test.cpp)
    beezer_add_unit_test(beezer/fs_utils/fs_utils.test.cpp)
    beezer_add_unit_test(beezer/input_alert.test.cpp)
    beezer_add_unit_test(beezer/main_window.test.cpp)
    beezer_add_unit_test(beezer/preferences.test.cpp)
    beezer_add_unit_test(beezer/prefs_window.test.cpp)
    beezer_add_unit_test(beezer/split_join.test.cpp)
    beezer_add_unit_test(beezer/startup_window.test.cpp)

    add_subdirectory(tests)
endif()
