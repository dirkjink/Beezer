find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

# Fuzz targets (tests/README.md): one fuzz/<Name>Fuzz.cpp per target. The
# file name is the convention the Fuzz workflow relies on as well, so the
# targets are found by it rather than listed twice.
file(GLOB fuzzTargetSources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/fuzz/*Fuzz.cpp")
# The fuzz targets of the archivers include their headers, which beezer_core
# keeps private
set(fuzzIncludeDirectories
    "${CMAKE_CURRENT_SOURCE_DIR}/fuzz"
    "${PROJECT_SOURCE_DIR}/Source/GZipArchiver"
    "${PROJECT_SOURCE_DIR}/Source/LhaArchiver"
    "${PROJECT_SOURCE_DIR}/Source/RarArchiver"
    "${PROJECT_SOURCE_DIR}/Source/TarArchiver"
    "${PROJECT_SOURCE_DIR}/Source/XzArchiver"
    "${PROJECT_SOURCE_DIR}/Source/ZipArchiver"
    "${PROJECT_SOURCE_DIR}/Source/z7Archiver")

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
    Ui/InstallationTest.cpp
    Ui/MainWindowTest.cpp
    Ui/PrefsWindowTest.cpp
    Ui/SettingsTest.cpp
    Ui/SplitJoinTest.cpp
    Ui/StartupWindowTest.cpp
    Ui/UiTest.cpp
    Ui/UiTest.h
    fuzz/FuzzRegressionTest.cpp
    ${fuzzTargetSources})
target_include_directories(beezer_tests PRIVATE ${fuzzIncludeDirectories})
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
    BEEZER_HAIKU_ICONS_DIR="${PROJECT_SOURCE_DIR}/external/NewGUI/libngui/data/icons/haiku/svg"
    BEEZER_FUZZ_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus"
    # InstallationTest: this build installed with this CMake (the desktop's ID, BEEZER_APP_ID,
    # comes with beezer::ui)
    BEEZER_BINARY_DIR="${PROJECT_BINARY_DIR}"
    BEEZER_CMAKE_COMMAND="${CMAKE_COMMAND}")
# InstallationTest installs the program
add_dependencies(beezer_tests beezer)
beezer_configure_target(beezer_tests)
# a deadlock between Beezer and an archive program ends the test, not the run
# Snapshots of the windows: the references are checked in under tests/snapshots, failed
# comparisons leave their reports in the build directory (as NewGUI's tests do)
gtest_discover_tests(beezer_tests
    EXTRA_ARGS
        "--snapshot-dir=${CMAKE_CURRENT_SOURCE_DIR}/snapshots"
        "--snapshot-report-dir=${PROJECT_BINARY_DIR}/snapshot-report"
    PROPERTIES TIMEOUT 120)

# libFuzzer executables, one per target: beezer_fuzz_<Name>. The list goes to
# fuzz-targets.txt in the build directory, for the Fuzz workflow.
if(BEEZER_FUZZING)
    set(fuzzTargetNames)
    foreach(source IN LISTS fuzzTargetSources)
        get_filename_component(name "${source}" NAME_WE)
        string(REGEX REPLACE "Fuzz$" "" name "${name}")
        add_executable(beezer_fuzz_${name} "${source}" fuzz/LibFuzzerMain.cpp)
        target_link_libraries(beezer_fuzz_${name} PRIVATE beezer::core)
        target_include_directories(beezer_fuzz_${name} PRIVATE ${fuzzIncludeDirectories})
        beezer_configure_target(beezer_fuzz_${name})
        target_link_options(beezer_fuzz_${name} PRIVATE -fsanitize=fuzzer)
        list(APPEND fuzzTargetNames ${name})
    endforeach()
    list(JOIN fuzzTargetNames "\n" fuzzTargetList)
    file(WRITE "${PROJECT_BINARY_DIR}/fuzz-targets.txt" "${fuzzTargetList}")
endif()
