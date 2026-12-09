# Beezer's core, the part without windows: the archivers and what they need.
# The archivers were add-ons loaded with load_add_on(); here they are linked
# in, archivers.cpp lists them.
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
# dirs. The archivers are internal: archivers.hpp hands them out as Archiver.
# ArjArchiver is not built: arj is in no distribution Beezer is built on, so
# it could not be tested.
target_sources(libbeezer
    PRIVATE
        libbeezer/app_utils.cpp
        libbeezer/archive_entry.cpp
        libbeezer/archiver.cpp
        libbeezer/archivers.cpp
        libbeezer/hash_table.cpp
        libbeezer/list_entry.cpp
        libbeezer/pipe_mgr.cpp
        libbeezer/archivers/bzip_archiver.cpp
        libbeezer/archivers/gzip_archiver.cpp
        libbeezer/archivers/lha_archiver.cpp
        libbeezer/archivers/rar_archiver.cpp
        libbeezer/archivers/scan_fields.cpp
        libbeezer/archivers/tar_archiver.cpp
        libbeezer/archivers/xz_archiver.cpp
        libbeezer/archivers/zip_archiver.cpp
        libbeezer/archivers/z7_archiver.cpp
    PUBLIC FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}
        FILES
            libbeezer/app_utils.hpp
            libbeezer/archive_entry.hpp
            libbeezer/archiver.hpp
            libbeezer/archivers.hpp
            libbeezer/hash_table.hpp
            libbeezer/list_entry.hpp
            libbeezer/msg_constants.hpp
            libbeezer/newgui.hpp
            libbeezer/pipe_mgr.hpp
            libbeezer/shared.hpp
    PUBLIC FILE_SET generated TYPE HEADERS
        BASE_DIRS ${PROJECT_BINARY_DIR}
        FILES
            ${PROJECT_BINARY_DIR}/libbeezer/export.hpp
            ${PROJECT_BINARY_DIR}/libbeezer/version.hpp
    PRIVATE FILE_SET private TYPE HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}
        FILES
            libbeezer/archivers/bzip_archiver.hpp
            libbeezer/archivers/bzip_strings.hpp
            libbeezer/archivers/factories.hpp
            libbeezer/archivers/gzip_archiver.hpp
            libbeezer/archivers/gzip_strings.hpp
            libbeezer/archivers/lha_archiver.hpp
            libbeezer/archivers/lha_strings.hpp
            libbeezer/archivers/rar_archiver.hpp
            libbeezer/archivers/rar_strings.hpp
            libbeezer/archivers/scan_fields.hpp
            libbeezer/archivers/tar_archiver.hpp
            libbeezer/archivers/xz_archiver.hpp
            libbeezer/archivers/xz_strings.hpp
            libbeezer/archivers/zip_archiver.hpp
            libbeezer/archivers/zip_strings.hpp
            libbeezer/archivers/z7_archiver.hpp
            libbeezer/archivers/z7_strings.hpp)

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
# with the main of NewGUI's test kit; the shared helper is
# libbeezer/private/temp_directory.hpp, the archives of the tests come from
# tests/data/.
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
# libbeezer/archiver.test.cpp -> target libbeezer.archiver.test
function(libbeezer_add_unit_test source)
    if(NOT libbeezer_unit_tests)
        return()
    endif()
    string(REGEX REPLACE "\\.cpp$" "" test_name "${source}")
    string(REPLACE "/" "." test_name "${test_name}")
    add_executable(${test_name} ${source})
    target_link_libraries(${test_name} PRIVATE libbeezer ngui::testkit_main)
    target_compile_definitions(${test_name} PRIVATE
        BEEZER_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data")
    gtest_discover_tests(${test_name}
        DISCOVERY_MODE PRE_TEST
        PROPERTIES TIMEOUT ${libbeezer_test_timeout})
endfunction()

libbeezer_add_unit_test(libbeezer/app_utils.test.cpp)
libbeezer_add_unit_test(libbeezer/archiver.test.cpp)
libbeezer_add_unit_test(libbeezer/archivers/scan_fields.test.cpp)

# --- Fuzz targets -------------------------------------------------------------------
# A fuzz target (*.fuzz.cpp next to the code, like a unit test) defines
# libFuzzer's entry point LLVMFuzzerTestOneInput and checks the invariants
# of the code under test (CONVENTION.md, section 9). It is built one of two
# ways:
# - regression, in every test run and with any compiler: linked with
#   fuzz/regression_main.cpp, it replays the empty input and its corpus
#   fuzz/corpus/<target>/ (static configurations only, as unit tests);
# - with LIBBEEZER_FUZZING (Clang, preset "fuzz"): a libFuzzer executable,
#   run by the nightly Fuzz workflow.
# libbeezer/archivers/zip_archiver.fuzz.cpp -> target libbeezer.archivers.zip_archiver.fuzz
function(libbeezer_add_fuzz_target source)
    string(REGEX REPLACE "\\.cpp$" "" name "${source}")
    string(REPLACE "/" "." name "${name}")
    if(LIBBEEZER_FUZZING)
        add_executable(${name} ${source})
        target_link_options(${name} PRIVATE -fsanitize=fuzzer)
    elseif(libbeezer_unit_tests)
        add_executable(${name} ${source} fuzz/regression_main.cpp)
        add_test(NAME ${name} COMMAND ${name} "${PROJECT_SOURCE_DIR}/fuzz/corpus/${name}")
        set_tests_properties(${name} PROPERTIES TIMEOUT ${libbeezer_test_timeout})
    else()
        return()
    endif()
    target_link_libraries(${name} PRIVATE libbeezer)
endfunction()

# The parsers of the archive programs' output, which comes from outside
libbeezer_add_fuzz_target(libbeezer/archivers/gzip_archiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/lha_archiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/rar_archiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/tar_archiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/xz_archiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/zip_archiver.fuzz.cpp)
libbeezer_add_fuzz_target(libbeezer/archivers/z7_archiver.fuzz.cpp)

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
