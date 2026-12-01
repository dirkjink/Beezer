# Beezer's windows and the program (NewGUI port). beezer_ui grows with the
# port; the Haiku build in Source/CMakeLists.txt keeps the files not yet
# ported.

set(beezerUiSource "${CMAKE_CURRENT_LIST_DIR}/Beezer")

add_library(beezer_ui STATIC
    ${beezerUiSource}/AboutWindow.cpp
    ${beezerUiSource}/BitmapPool.cpp
    ${beezerUiSource}/ImageButton.cpp
    ${beezerUiSource}/ImageLoader.cpp
    ${beezerUiSource}/LangStrings.cpp
    ${beezerUiSource}/Preferences.cpp
    ${beezerUiSource}/RecentMgr.cpp
    ${beezerUiSource}/RuleMgr.cpp
    ${beezerUiSource}/StartupWindow.cpp
    ${beezerUiSource}/ToolsMenu.cpp)
add_library(beezer::ui ALIAS beezer_ui)

target_include_directories(beezer_ui PUBLIC ${beezerUiSource})
find_package(PNG REQUIRED)
target_link_libraries(beezer_ui
    PUBLIC
        beezer::core
        ngui::ngui
        ngui::svg
    PRIVATE
        PNG::PNG)
beezer_configure_target(beezer_ui)
