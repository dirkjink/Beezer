find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(beezer_tests
    Core/AppUtilsTest.cpp
    Core/ArchiverTest.cpp
    HaikuKits/CoexistenceTest.cpp
    HaikuKits/FindDirectoryTest.cpp
    HaikuKits/ListTest.cpp
    HaikuKits/StorageTest.cpp
    HaikuKits/StringTest.cpp
    HaikuKits/ThreadTest.cpp
    HaikuKits/TempDirectory.h
    Ui/AboutWindowTest.cpp
    Ui/AddOnWindowTest.cpp
    Ui/BeezerAppTest.cpp
    Ui/InputAlertTest.cpp
    Ui/MainWindowTest.cpp
    Ui/PrefsWindowTest.cpp
    Ui/SettingsTest.cpp
    Ui/SplitJoinTest.cpp
    Ui/StartupWindowTest.cpp
    Ui/UiTest.cpp
    Ui/UiTest.h)
target_link_libraries(beezer_tests PRIVATE
    beezer::core
    beezer::haiku_kits
    beezer::ui
    ngui::ngui
    ngui::skia
    ngui::svg
    ngui::text
    ngui::testkit_main)
# Beezer's icons and pictures and Haiku's icons, from the source trees
target_compile_definitions(beezer_tests PRIVATE
    BEEZER_ICONS_DIR="${PROJECT_SOURCE_DIR}/data/icons/beezer"
    BEEZER_IMAGES_DIR="${PROJECT_SOURCE_DIR}/data/images"
    BEEZER_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Core/data"
    BEEZER_HAIKU_ICONS_DIR="${PROJECT_SOURCE_DIR}/external/NewGUI/data/icons/haiku/svg")
beezer_configure_target(beezer_tests)
# a deadlock between Beezer and an archive program ends the test, not the run
# Snapshots of the windows: the references are checked in under tests/snapshots, failed
# comparisons leave their reports in the build directory (as NewGUI's tests do)
gtest_discover_tests(beezer_tests
    EXTRA_ARGS
        "--snapshot-dir=${CMAKE_CURRENT_SOURCE_DIR}/snapshots"
        "--snapshot-report-dir=${PROJECT_BINARY_DIR}/snapshot-report"
    PROPERTIES TIMEOUT 120)
