# Beezer on NewGUI:
#   - Source/HaikuKits: Haiku's Storage Kit and the parts of the Support Kit
#     Beezer needs (BString, BList), as Haiku builds them for its own tools
#     on Linux
#   - external/NewGUI: the toolkit (git submodule)

cmake_minimum_required(VERSION 3.27)

if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
endif()

project(Beezer
    VERSION 0.9.9
    DESCRIPTION "Archive manager, ported from Haiku to NewGUI"
    HOMEPAGE_URL "https://github.com/dirkjink/Beezer"
    LANGUAGES C CXX)

option(BEEZER_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(BEEZER_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(BEEZER_COVERAGE "Instrument for coverage measurement (GCC and Clang)" OFF)
option(BEEZER_BUILD_API_DOCS "Add the target beezer_api_docs (requires Doxygen)" OFF)
option(BEEZER_FUZZING "Build the libFuzzer executables with sanitizers (Clang)" OFF)
option(BEEZER_STRIP "Link the program without symbols and debug information" OFF)

if(BEEZER_FUZZING AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "BEEZER_FUZZING requires Clang (libFuzzer)")
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "The port supports Linux for now")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(BeezerCompilerOptions)

# NewGUI with what an application needs: Skia draws, SDL3 opens the windows,
# the text system shapes the text, lunasvg draws the icons, AccessKit talks to
# screen readers. Its tests and tools are its own.
set(LIBNGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SKIA ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SDL3 ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_TEXT ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SVG ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_ACCESSKIT ON CACHE BOOL "" FORCE)
# NewGUI's test kit for the tests of Beezer's windows (headless platform,
# Driver, snapshots)
set(LIBNGUI_BUILD_TESTKIT ${BEEZER_BUILD_TESTS} CACHE BOOL "" FORCE)
# The library package only: NewGUI's workspace (external/NewGUI) would add its
# tools and switch its tests on.
add_subdirectory(external/NewGUI/libngui EXCLUDE_FROM_ALL)

add_subdirectory(Source/HaikuKits)
include(Source/BeezerCore.cmake)
include(Source/BeezerApp.cmake)
include(BeezerInstall)

if(BEEZER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(BEEZER_BUILD_API_DOCS)
    include(BeezerApiDocs)
endif()
