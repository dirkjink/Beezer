# Workspace (superbuild): composes independent packages. Each package below
# also builds on its own; nothing here is required by them.
#   - libhaiku_kits: Haiku's Storage Kit and the parts of its Support Kit that
#     Beezer needs, as Haiku builds them for its own tools on Linux
#   - libbeezer: Beezer's core, the archivers and what they need
#   - beezer: the program with its windows
#   - external/NewGUI: the toolkit (git submodule)
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
        "and CMakeFiles/, then use a preset: cmake --preset dev")
endif()
if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
endif()
# The workspace version is the release version: the tag vX.Y.Z and
# "version-semver" in vcpkg.json must match it (.github/workflows/release.yml,
# docs/RELEASE.md). The packages keep their own versions in their project()
# calls.
project(beezer-workspace VERSION 0.9.9
    DESCRIPTION "Archive manager, ported from Haiku to NewGUI"
    HOMEPAGE_URL "https://github.com/dirkjink/Beezer"
    LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "The port supports Linux for now")
endif()

include(CTest)

# Packages enable their tests by default only when top-level; in the
# workspace we want all of them.
set(LIBHAIKU_KITS_BUILD_TESTS ON)
set(LIBBEEZER_BUILD_TESTS ON)
set(BEEZER_BUILD_TESTS ON)

# --- Submodules (docs/THIRD_PARTY.md, rule 7) ----------------------------------------
# Once for all submodules: "+" in front means checked out at another commit
# than this checkout records, "U" a merge conflict. A warning, not an error:
# during an update (docs/THIRD_PARTY.md) that is intended.
find_package(Git QUIET)
if(Git_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
    execute_process(COMMAND ${GIT_EXECUTABLE} submodule status --recursive
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE submodule_status ERROR_QUIET)
    if(submodule_status MATCHES "(^|\n)[+U]")
        message(WARNING "A submodule is not at the recorded commit:\n"
            "${submodule_status}Unless you are updating it, run: "
            "git submodule update --init --recursive")
    endif()
endif()
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/NewGUI/libngui/CMakeLists.txt)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
        message(FATAL_ERROR "Submodule external/NewGUI is missing. "
            "Run: git submodule update --init --recursive")
    else()
        message(FATAL_ERROR "external/NewGUI is empty: this source tree is no git "
            "checkout but an archive made without submodules. Use "
            "a clone or a complete archive (docs/THIRD_PARTY.md).")
    endif()
endif()

# NewGUI with what an application needs: Skia draws, SDL3 opens the windows,
# the text system shapes the text, lunasvg draws the icons, AccessKit talks to
# screen readers. The library package only: NewGUI's workspace
# (external/NewGUI) would add its tools and switch its tests on. Its test kit
# drives the tests of Beezer's windows (headless platform, Driver, snapshots).
# NewGUI is checked by its own CI: no warnings and no clang-tidy here.
set(LIBNGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SKIA ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SDL3 ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_TEXT ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SVG ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_ACCESSKIT ON CACHE BOOL "" FORCE)
if(BUILD_TESTING)
    set(LIBNGUI_BUILD_TESTKIT ON CACHE BOOL "" FORCE)
endif()
block()
    set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
    set(CMAKE_CXX_CLANG_TIDY "")
    string(APPEND CMAKE_CXX_FLAGS " -w")
    add_subdirectory(external/NewGUI/libngui EXCLUDE_FROM_ALL SYSTEM)
endblock()

# Order matters only for if(NOT TARGET ...) lookups: producers first.
add_subdirectory(libhaiku_kits)
add_subdirectory(libbeezer)
add_subdirectory(beezer)
