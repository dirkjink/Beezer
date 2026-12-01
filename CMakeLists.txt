# Beezer on NewGUI.
#
# The Haiku build in Source/CMakeLists.txt (UseHaiku) stays until the port
# has replaced it; this build grows with the port, step by step:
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

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "The port supports Linux for now")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(BeezerCompilerOptions)

# NewGUI's core library (no backend yet); its tests and tools are its own.
set(NGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NGUI_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/NewGUI EXCLUDE_FROM_ALL)

add_subdirectory(Source/HaikuKits)
include(Source/BeezerCore.cmake)

if(BEEZER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
