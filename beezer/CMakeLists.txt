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
        beezer/AboutWindow.cpp
        beezer/AddOnWindow.cpp
        beezer/ArchiverMgr.cpp
        beezer/ArkInfoWindow.cpp
        beezer/BarberPole.cpp
        beezer/Beezer.cpp
        beezer/BeezerListView.cpp
        beezer/BeezerStringView.cpp
        beezer/BevelView.cpp
        beezer/BitmapMenuItem.cpp
        beezer/BitmapPool.cpp
        beezer/CommentWindow.cpp
        beezer/FSUtils/FSUtils.cpp
        beezer/FileJoiner/FileJoinerWindow.cpp
        beezer/FileJoiner/Joiner.cpp
        beezer/FileSplitter/FileSplitterWindow.cpp
        beezer/ImageButton.cpp
        beezer/ImageLoader.cpp
        beezer/InfoBar.cpp
        beezer/InputAlert.cpp
        beezer/LangStrings.cpp
        beezer/LocalUtils.cpp
        beezer/LogTextView.cpp
        beezer/LogWindow.cpp
        beezer/MainMenu.cpp
        beezer/MainWindow.cpp
        beezer/Preferences.cpp
        beezer/PrefsListItem.cpp
        beezer/PrefsView.cpp
        beezer/PrefsViewAdd.cpp
        beezer/PrefsViewExtract.cpp
        beezer/PrefsViewInterface.cpp
        beezer/PrefsViewMisc.cpp
        beezer/PrefsViewPaths.cpp
        beezer/PrefsViewRecent.cpp
        beezer/PrefsViewState.cpp
        beezer/PrefsViewWindows.cpp
        beezer/PrefsWindow.cpp
        beezer/ProgressWindow.cpp
        beezer/RecentMgr.cpp
        beezer/RegExString/RegExString.cpp
        beezer/RegExString/RegExp.cpp
        beezer/RuleMgr.cpp
        beezer/SearchWindow.cpp
        beezer/SelectDirPanel.cpp
        beezer/StartupWindow.cpp
        beezer/StaticBitmapView.cpp
        beezer/StatusWindow.cpp
        beezer/ToolBar.cpp
        beezer/ToolsMenu.cpp
        beezer/WindowMgr.cpp
    PUBLIC FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}
        FILES
            beezer/AboutWindow.hpp
            beezer/AddOnWindow.hpp
            beezer/AppConstants.hpp
            beezer/ArchiverMgr.hpp
            beezer/ArkInfoWindow.hpp
            beezer/BarberPole.hpp
            beezer/Beezer.hpp
            beezer/BeezerListView.hpp
            beezer/BeezerStringView.hpp
            beezer/BevelView.hpp
            beezer/BitmapMenuItem.hpp
            beezer/BitmapPool.hpp
            beezer/CommentWindow.hpp
            beezer/DrawUtils.hpp
            beezer/FSUtils/FSUtils.hpp
            beezer/FileJoiner/FileJoinerWindow.hpp
            beezer/FileJoiner/Joiner.hpp
            beezer/FileSplitter/FileSplitterWindow.hpp
            beezer/ImageButton.hpp
            beezer/ImageLoader.hpp
            beezer/InfoBar.hpp
            beezer/InputAlert.hpp
            beezer/LangStrings.hpp
            beezer/LocalUtils.hpp
            beezer/LogTextView.hpp
            beezer/LogWindow.hpp
            beezer/MainMenu.hpp
            beezer/MainWindow.hpp
            beezer/Preferences.hpp
            beezer/PrefsFields.hpp
            beezer/PrefsListItem.hpp
            beezer/PrefsView.hpp
            beezer/PrefsViewAdd.hpp
            beezer/PrefsViewExtract.hpp
            beezer/PrefsViewInterface.hpp
            beezer/PrefsViewMisc.hpp
            beezer/PrefsViewPaths.hpp
            beezer/PrefsViewRecent.hpp
            beezer/PrefsViewState.hpp
            beezer/PrefsViewWindows.hpp
            beezer/PrefsWindow.hpp
            beezer/ProgressWindow.hpp
            beezer/RecentMgr.hpp
            beezer/RegExString/RegExString.hpp
            beezer/RegExString/RegExp.hpp
            beezer/RuleDefaults.hpp
            beezer/RuleMgr.hpp
            beezer/SearchWindow.hpp
            beezer/SelectDirPanel.hpp
            beezer/StartupWindow.hpp
            beezer/StaticBitmapView.hpp
            beezer/StatusWindow.hpp
            beezer/ToolBar.hpp
            beezer/ToolsMenu.hpp
            beezer/UIConstants.hpp
            beezer/WindowMgr.hpp)

# Open Tracker's regular expressions (beezer/RegExString, its own license):
# foreign code like Haiku's in libhaiku_kits, so clang-tidy skips it
# (CONVENTION.md, section "Beezer").
set_source_files_properties(beezer/RegExString/RegExString.cpp beezer/RegExString/RegExp.cpp
    PROPERTIES SKIP_LINTING ON)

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
# (Beezer::Beezer(), SetAppMetadata())
set(BEEZER_APP_ID "io.github.dirkjink.Beezer")
target_compile_definitions(beezer_objects PUBLIC BEEZER_APP_ID="${BEEZER_APP_ID}")
# The build date of the about window; string(TIMESTAMP) follows
# SOURCE_DATE_EPOCH, so a reproducible build has the date of its sources
string(TIMESTAMP beezer_build_date "%Y-%m-%d" UTC)
set_property(SOURCE beezer/Beezer.cpp APPEND PROPERTY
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
# shared helpers come from tests/support/. Snapshots: the references are
# checked in under tests/snapshots/, failed comparisons leave their HTML
# reports in <build>/snapshot-report (a CI artifact).
if(BUILD_TESTING AND BEEZER_BUILD_TESTS)
    find_package(GTest CONFIG REQUIRED)
    include(GoogleTest)

    add_library(beezer_test_support STATIC tests/support/UiTest.cpp)
    target_include_directories(beezer_test_support PUBLIC "${PROJECT_SOURCE_DIR}/tests")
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
    # beezer/MainWindow.test.cpp -> target beezer.MainWindow.test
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

    beezer_add_unit_test(beezer/AboutWindow.test.cpp)
    beezer_add_unit_test(beezer/AddOnWindow.test.cpp)
    beezer_add_unit_test(beezer/Beezer.test.cpp)
    beezer_add_unit_test(beezer/InputAlert.test.cpp)
    beezer_add_unit_test(beezer/MainWindow.test.cpp)
    beezer_add_unit_test(beezer/Preferences.test.cpp)
    beezer_add_unit_test(beezer/PrefsWindow.test.cpp)
    beezer_add_unit_test(beezer/SplitJoin.test.cpp)
    beezer_add_unit_test(beezer/StartupWindow.test.cpp)

    add_subdirectory(tests)
endif()
