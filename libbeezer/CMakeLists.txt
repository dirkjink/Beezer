# Beezer's core, the part without windows: the archivers and what they need.
# The archivers were add-ons loaded with load_add_on(); here they are linked
# in, Archivers.cpp lists them.
cmake_minimum_required(VERSION 3.28...4.4)

# In-source builds would drop generated headers (export.hpp, version.hpp)
# right next to the real ones in libbeezer/libbeezer/. Checked before
# project() so it fails before compiler detection.
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
        "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()

project(libbeezer VERSION 0.9.9
    DESCRIPTION "Beezer's archivers: lists, extracts and creates archives with the system's programs"
    LANGUAGES CXX)

# Tests are on by default only when this package is the top-level project.
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
option(LIBBEEZER_BUILD_TESTS "Build libbeezer's unit and fuzz-regression tests" ${PROJECT_IS_TOP_LEVEL})
option(LIBBEEZER_BUILD_API_DOCS "Add the target libbeezer_api_docs (requires Doxygen)" OFF)
option(LIBBEEZER_FUZZING "Build the fuzz targets as libFuzzer executables (Clang)" OFF)
if(LIBBEEZER_FUZZING AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "LIBBEEZER_FUZZING requires Clang (libFuzzer); use the preset fuzz with CXX=clang++")
endif()

include(GenerateExportHeader)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# Haiku's kits and NewGUI: in the workspace from the sibling package and the
# submodule, standalone as installed packages.
if(NOT TARGET haiku_kits::haiku_kits)
    find_package(libhaiku_kits 0.9 CONFIG REQUIRED)
endif()
if(NOT TARGET ngui::ngui)
    find_package(libngui CONFIG REQUIRED)
endif()

# --- Library target -----------------------------------------------------------
# Target name keeps the lib prefix (unique in a workspace), the file name and
# the exported name drop it: libbeezer.a / libbeezer.so, imported as
# beezer::beezer.
add_library(libbeezer)
add_library(beezer::beezer ALIAS libbeezer)
set_target_properties(libbeezer PROPERTIES
    OUTPUT_NAME               beezer
    EXPORT_NAME               beezer
    DEBUG_POSTFIX             d
    VERSION                   ${PROJECT_VERSION}
    SOVERSION                 ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET     hidden
    VISIBILITY_INLINES_HIDDEN ON)

generate_export_header(libbeezer
    BASE_NAME        libbeezer
    EXPORT_FILE_NAME ${PROJECT_BINARY_DIR}/libbeezer/export.hpp)
configure_file(libbeezer/version.hpp.in ${PROJECT_BINARY_DIR}/libbeezer/version.hpp @ONLY)

# All file sets are created here, in the package root, with explicit base
# dirs. The archivers are internal: Archivers.hpp hands them out as Archiver.
# ArjArchiver is not built: arj is in no distribution Beezer is built on, so
# it could not be tested.
target_sources(libbeezer
    PRIVATE
        libbeezer/AppUtils.cpp
        libbeezer/ArchiveEntry.cpp
        libbeezer/Archiver.cpp
        libbeezer/Archivers.cpp
        libbeezer/HashTable.cpp
        libbeezer/ListEntry.cpp
        libbeezer/PipeMgr.cpp
        libbeezer/archivers/BZipArchiver.cpp
        libbeezer/archivers/GZipArchiver.cpp
        libbeezer/archivers/LhaArchiver.cpp
        libbeezer/archivers/RarArchiver.cpp
        libbeezer/archivers/TarArchiver.cpp
        libbeezer/archivers/XzArchiver.cpp
        libbeezer/archivers/ZipArchiver.cpp
        libbeezer/archivers/z7Archiver.cpp
    PUBLIC FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}
        FILES
            libbeezer/AppUtils.hpp
            libbeezer/ArchiveEntry.hpp
            libbeezer/Archiver.hpp
            libbeezer/Archivers.hpp
            libbeezer/HashTable.hpp
            libbeezer/ListEntry.hpp
            libbeezer/MsgConstants.hpp
            libbeezer/NewGUI.hpp
            libbeezer/PipeMgr.hpp
            libbeezer/Shared.hpp
    PUBLIC FILE_SET generated TYPE HEADERS
        BASE_DIRS ${PROJECT_BINARY_DIR}
        FILES
            ${PROJECT_BINARY_DIR}/libbeezer/export.hpp
            ${PROJECT_BINARY_DIR}/libbeezer/version.hpp
    PRIVATE FILE_SET private TYPE HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}
        FILES
            libbeezer/archivers/BZipArchiver.hpp
            libbeezer/archivers/BZipStrings.hpp
            libbeezer/archivers/GZipArchiver.hpp
            libbeezer/archivers/GZipStrings.hpp
            libbeezer/archivers/LhaArchiver.hpp
            libbeezer/archivers/LhaStrings.hpp
            libbeezer/archivers/RarArchiver.hpp
            libbeezer/archivers/RarStrings.hpp
            libbeezer/archivers/TarArchiver.hpp
            libbeezer/archivers/XzArchiver.hpp
            libbeezer/archivers/XzStrings.hpp
            libbeezer/archivers/ZipArchiver.hpp
            libbeezer/archivers/ZipStrings.hpp
            libbeezer/archivers/z7Archiver.hpp
            libbeezer/archivers/z7Strings.hpp)

target_compile_features(libbeezer PUBLIC cxx_std_23)
if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(libbeezer PUBLIC LIBBEEZER_STATIC_DEFINE)
endif()
target_link_libraries(libbeezer PUBLIC
    haiku_kits::haiku_kits
    ngui::ngui)

# --- Unit tests -------------------------------------------------------------------
# Unit tests (*.test.cpp next to the code) exercise internals. With hidden
# visibility those symbols are not exported from a shared library, so unit
# tests run in static configurations only. One GoogleTest executable each,
# with the main of NewGUI's test kit; the shared helpers come from tests/
# (support/TempDirectory.hpp), the archives of the tests from tests/data/.
get_target_property(libbeezer_type libbeezer TYPE)
if(BUILD_TESTING AND LIBBEEZER_BUILD_TESTS AND libbeezer_type STREQUAL "STATIC_LIBRARY")
    set(libbeezer_unit_tests ON)
    find_package(GTest CONFIG REQUIRED)
    include(GoogleTest)
else()
    set(libbeezer_unit_tests OFF)
endif()
# A test that hangs (a deadlock between Beezer and an archive program) fails
# after two minutes instead of holding the run.
set(libbeezer_test_timeout 120)

# libbeezer_add_unit_test(<source>): <source> is relative to the package root.
# libbeezer/Archiver.test.cpp -> target libbeezer.Archiver.test
function(libbeezer_add_unit_test source)
    if(NOT libbeezer_unit_tests)
        return()
    endif()
    string(REGEX REPLACE "\\.cpp$" "" test_name "${source}")
    string(REPLACE "/" "." test_name "${test_name}")
    add_executable(${test_name} ${source})
    target_link_libraries(${test_name} PRIVATE libbeezer ngui::testkit_main)
    target_include_directories(${test_name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${test_name} PRIVATE
        BEEZER_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data")
    gtest_discover_tests(${test_name}
        DISCOVERY_MODE PRE_TEST
        PROPERTIES TIMEOUT ${libbeezer_test_timeout})
endfunction()

libbeezer_add_unit_test(libbeezer/AppUtils.test.cpp)
libbeezer_add_unit_test(libbeezer/Archiver.test.cpp)

# --- Fuzz targets -------------------------------------------------------------------
# A fuzz target (*.fuzz.cpp next to the code, like a unit test) defines its
# body with BEEZER_FUZZ_TARGET (fuzz/FuzzTarget.hpp) and checks the
# invariants of the code under test with BEEZER_FUZZ_CHECK (CONVENTION.md,
# section 9). fuzz/LibFuzzerMain.cpp turns it into libFuzzer's entry point
# LLVMFuzzerTestOneInput. It is built one of two ways:
# - regression, in every test run and with any compiler: linked with
#   fuzz/regression_main.cpp, it replays the empty input and its corpus
#   fuzz/corpus/<target>/ (static configurations only, as unit tests);
# - with LIBBEEZER_FUZZING (Clang, preset "fuzz"): a libFuzzer executable,
#   run by the nightly Fuzz workflow.
# libbeezer/archivers/ZipArchiver.fuzz.cpp -> target libbeezer.archivers.ZipArchiver.fuzz
function(libbeezer_add_fuzz_target source)
    string(REGEX REPLACE "\\.cpp$" "" name "${source}")
    string(REPLACE "/" "." name "${name}")
    if(LIBBEEZER_FUZZING)
        add_executable(${name} ${source} fuzz/LibFuzzerMain.cpp)
        target_link_options(${name} PRIVATE -fsanitize=fuzzer)
    elseif(libbeezer_unit_tests)
        add_executable(${name} ${source} fuzz/LibFuzzerMain.cpp fuzz/regression_main.cpp)
        add_test(NAME ${name} COMMAND ${name} "${PROJECT_SOURCE_DIR}/fuzz/corpus/${name}")
        set_tests_properties(${name} PROPERTIES TIMEOUT ${libbeezer_test_timeout})
    else()
        return()
    endif()
    target_link_libraries(${name} PRIVATE libbeezer)
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/fuzz")
endfunction()

# The parsers of the archive programs' output, which comes from outside
libbeezer_add_fuzz_target(libbeezer/archivers/GZipArchiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/LhaArchiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/RarArchiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/TarArchiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/XzArchiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/ZipArchiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/z7Archiver.fuzz.cpp)

# --- API reference ----------------------------------------------------------------
if(LIBBEEZER_BUILD_API_DOCS)
    include(cmake/libbeezer-api-docs.cmake)
endif()

# --- Installation and package export -------------------------------------------
install(TARGETS libbeezer EXPORT libbeezer-targets
    FILE_SET HEADERS
    FILE_SET generated)
install(EXPORT libbeezer-targets
    NAMESPACE   beezer::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libbeezer)
configure_package_config_file(cmake/libbeezer-config.cmake.in
    ${PROJECT_BINARY_DIR}/libbeezer-config.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libbeezer)
write_basic_package_version_file(${PROJECT_BINARY_DIR}/libbeezer-config-version.cmake
    COMPATIBILITY SameMajorVersion)
install(FILES
        ${PROJECT_BINARY_DIR}/libbeezer-config.cmake
        ${PROJECT_BINARY_DIR}/libbeezer-config-version.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libbeezer)
