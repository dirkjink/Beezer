# Beezer's windows and the program (NewGUI port).

set(beezerUiSource "${CMAKE_CURRENT_LIST_DIR}/Beezer")

add_library(beezer_ui STATIC
    ${beezerUiSource}/AboutWindow.cpp
    ${beezerUiSource}/AddOnWindow.cpp
    ${beezerUiSource}/ArchiverMgr.cpp
    ${beezerUiSource}/ArkInfoWindow.cpp
    ${beezerUiSource}/BarberPole.cpp
    ${beezerUiSource}/Beezer.cpp
    ${beezerUiSource}/BeezerListView.cpp
    ${beezerUiSource}/BeezerStringView.cpp
    ${beezerUiSource}/BevelView.cpp
    ${beezerUiSource}/BitmapMenuItem.cpp
    ${beezerUiSource}/BitmapPool.cpp
    ${beezerUiSource}/CommentWindow.cpp
    ${beezerUiSource}/FSUtils/FSUtils.cpp
    ${beezerUiSource}/FileJoiner/FileJoinerWindow.cpp
    ${beezerUiSource}/FileJoiner/Joiner.cpp
    ${beezerUiSource}/FileSplitter/FileSplitterWindow.cpp
    ${beezerUiSource}/ImageButton.cpp
    ${beezerUiSource}/ImageLoader.cpp
    ${beezerUiSource}/InfoBar.cpp
    ${beezerUiSource}/InputAlert.cpp
    ${beezerUiSource}/LangStrings.cpp
    ${beezerUiSource}/LocalUtils.cpp
    ${beezerUiSource}/LogTextView.cpp
    ${beezerUiSource}/LogWindow.cpp
    ${beezerUiSource}/MainMenu.cpp
    ${beezerUiSource}/MainWindow.cpp
    ${beezerUiSource}/Preferences.cpp
    ${beezerUiSource}/PrefsListItem.cpp
    ${beezerUiSource}/PrefsView.cpp
    ${beezerUiSource}/PrefsViewAdd.cpp
    ${beezerUiSource}/PrefsViewExtract.cpp
    ${beezerUiSource}/PrefsViewInterface.cpp
    ${beezerUiSource}/PrefsViewMisc.cpp
    ${beezerUiSource}/PrefsViewPaths.cpp
    ${beezerUiSource}/PrefsViewRecent.cpp
    ${beezerUiSource}/PrefsViewState.cpp
    ${beezerUiSource}/PrefsViewWindows.cpp
    ${beezerUiSource}/PrefsWindow.cpp
    ${beezerUiSource}/ProgressWindow.cpp
    ${beezerUiSource}/RecentMgr.cpp
    ${beezerUiSource}/RegExString/RegExp.cpp
    ${beezerUiSource}/RegExString/RegExString.cpp
    ${beezerUiSource}/RuleMgr.cpp
    ${beezerUiSource}/SearchWindow.cpp
    ${beezerUiSource}/SelectDirPanel.cpp
    ${beezerUiSource}/StartupWindow.cpp
    ${beezerUiSource}/StaticBitmapView.cpp
    ${beezerUiSource}/StatusWindow.cpp
    ${beezerUiSource}/ToolBar.cpp
    ${beezerUiSource}/ToolsMenu.cpp
    ${beezerUiSource}/WindowMgr.cpp)
add_library(beezer::ui ALIAS beezer_ui)

target_include_directories(beezer_ui PUBLIC ${beezerUiSource} ${beezerUiSource}/FSUtils
    ${beezerUiSource}/RegExString ${beezerUiSource}/FileJoiner ${beezerUiSource}/FileSplitter)
find_package(PNG REQUIRED)
target_link_libraries(beezer_ui
    PUBLIC
        beezer::core
        ngui::ngui
        ngui::svg
    PRIVATE
        PNG::PNG)
beezer_configure_target(beezer_ui)

# The program. Beside it in the build tree: Beezer's icons (icons/beezer), Haiku's icons that NewGUI
# does not build in (icons/haiku) and Beezer's pictures (images), where BitmapPool and ImageLoader
# look for them, and the manual (docs), which Help opens. An installation puts them in
# share/beezer (cmake/BeezerInstall.cmake).
add_executable(beezer ${beezerUiSource}/main.cpp)
target_link_libraries(beezer
    PRIVATE
        beezer::ui
        ngui::sdl3
        ngui::skia
        ngui::svg
        ngui::text)
# The ID the desktop knows Beezer by: the names of its desktop file, AppStream metadata and icon
# (data/desktop), and its windows' and notifications' (Beezer::Beezer(), SetAppMetadata())
set(BEEZER_APP_ID "io.github.dirkjink.Beezer")
target_compile_definitions(beezer_ui PUBLIC BEEZER_APP_ID="${BEEZER_APP_ID}")
# The build date of the about window; string(TIMESTAMP) follows SOURCE_DATE_EPOCH, so a
# reproducible build has the date of its sources
string(TIMESTAMP beezerBuildDate "%Y-%m-%d" UTC)
set_property(SOURCE ${beezerUiSource}/Beezer.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS BEEZER_BUILD_DATE="${beezerBuildDate}")
# The version of the about window is the project's
target_compile_definitions(beezer_ui PUBLIC BEEZER_VERSION="${PROJECT_VERSION}")
beezer_configure_target(beezer)
# Stripped (preset package): the symbols and debug information of the program and of the static
# vcpkg libraries are half its size, and only a debugger needs them; the build gives the
# program as it ships, so an installation needs no --strip
if(BEEZER_STRIP)
    target_link_options(beezer PRIVATE -s)
endif()
add_custom_command(TARGET beezer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/data/icons/beezer" "$<TARGET_FILE_DIR:beezer>/icons/beezer"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/external/NewGUI/libngui/data/icons/haiku/svg" "$<TARGET_FILE_DIR:beezer>/icons/haiku"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/data/images" "$<TARGET_FILE_DIR:beezer>/images"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${beezerUiSource}/docs" "$<TARGET_FILE_DIR:beezer>/docs"
    VERBATIM)
