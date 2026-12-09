# Haiku's Storage Kit and the parts of its Support Kit that Beezer needs, as
# Haiku builds them for its own tools on Linux (see README.md): the file
# system calls of libroot (_kern_*) on POSIX, attributes as extended
# attributes (xattr), and the classes of src/build/libbe and src/kits on top.
#
# A deliberate exception to the P1204R0 layout (README.md, docs/THIRD_PARTY.md
# and CONVENTION.md, "Beezer"): the package is Haiku's code with Haiku's
# paths and includes (<Entry.h>), so that every file can be diffed against
# Haiku's. Like code in third_party/ it is not checked by clang-tidy; unlike
# it, it builds without warnings, so the presets' warnings stay on.
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
        "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()

project(libhaiku_kits VERSION 0.9.9
    DESCRIPTION "Haiku's Storage Kit and parts of its Support Kit on Linux, for Beezer"
    LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
option(LIBHAIKU_KITS_BUILD_TESTS "Build libhaiku_kits' functional tests" ${PROJECT_IS_TOP_LEVEL})

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(libhaiku_kits)
add_library(haiku_kits::haiku_kits ALIAS libhaiku_kits)
set_target_properties(libhaiku_kits PROPERTIES
    OUTPUT_NAME haiku_kits
    EXPORT_NAME haiku_kits
    DEBUG_POSTFIX d
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    # Haiku's code relies on GNU extensions, as Haiku builds it
    CXX_EXTENSIONS ON
    # Haiku's code, checked by Haiku: not by this workspace's clang-tidy
    CXX_CLANG_TIDY "")
# Haiku's build does not warn about implicit narrowing conversions, and its
# code relies on them (int32 from ssize_t, uint32 from size_t); the kits stay
# comparable with Haiku instead of gaining casts. Only for the kits' own
# sources: their headers, which Beezer's code includes, build without one.
target_compile_options(libhaiku_kits PRIVATE -Wno-conversion)

# libroot for the host (src/build/libroot)
set(libhaiku_kits_libroot_sources
    src/build/libroot/atomic.cpp
    src/build/libroot/byteorder.cpp
    src/build/libroot/errors.cpp
    src/build/libroot/find_directory.cpp
    src/build/libroot/fs.cpp
    src/build/libroot/fs_attr.cpp
    src/build/libroot/fs_descriptors.cpp
    src/build/libroot/misc.cpp
    src/build/libroot/sem.cpp
    src/build/libroot/thread.cpp)
target_sources(libhaiku_kits PRIVATE
    ${libhaiku_kits_libroot_sources}
    # Storage Kit (src/build/libbe/storage, src/kits/storage)
    src/build/libbe/storage/Directory.cpp
    src/build/libbe/storage/Entry.cpp
    src/build/libbe/storage/File.cpp
    src/build/libbe/storage/Node.cpp
    src/build/libbe/storage/NodeInfo.cpp
    src/build/libbe/storage/Statable.cpp
    src/build/libbe/storage/Volume.cpp
    src/kits/storage/EntryList.cpp
    src/kits/storage/FindDirectory.cpp
    src/kits/storage/Path.cpp
    src/kits/storage/SymLink.cpp
    src/kits/storage/storage_support.cpp
    # Support Kit (src/kits/support)
    src/kits/support/DataIO.cpp
    src/kits/support/Flattenable.cpp
    src/kits/support/List.cpp
    src/kits/support/String.cpp
    src/kits/support/StringList.cpp)
target_compile_features(libhaiku_kits PUBLIC cxx_std_23)

# What the code of Haiku's build tools is compiled with (Haiku's
# build/jam/BuildSetup, HOST_BE_API_*): the compatibility header first, the
# platform and the use of extended attributes. Users of the kits need them
# as well, as the headers depend on them.
target_compile_definitions(libhaiku_kits PUBLIC
    HAIKU_HOST_PLATFORM_LINUX
    HAIKU_HOST_USE_XATTR
    _GNU_SOURCE
    _FILE_OFFSET_BITS=64
    __STDC_FORMAT_MACROS
    __STDC_LIMIT_MACROS)
# Haiku's type codes are multi-character constants ('PNG ', B_STRING_TYPE),
# in the kits' headers as in Beezer's code; GCC and Clang give them the value
# Haiku expects.
set(libhaiku_kits_compatibility_header headers/build/BeOSBuildCompatibility.h)
target_compile_options(libhaiku_kits PUBLIC
    "SHELL:-include $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/${libhaiku_kits_compatibility_header}>$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_INCLUDEDIR}/haiku_kits/build/BeOSBuildCompatibility.h>"
    -Wno-multichar)
# The compatibility header maps errno and the E* constants to Haiku's error
# codes, as Beezer's code expects them; but it would also turn close(),
# dup2() and the other file descriptor functions into macros for libroot's
# own descriptors, which would redirect the pipes Beezer opens to its
# archivers and every method named like them (std::ofstream::close()).
# Users of the kits get the functions of the system; the kits' own sources
# are compiled as Haiku compiles them.
target_compile_definitions(libhaiku_kits INTERFACE
    _HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS=1)
# The public include directories as Haiku's build sets them; installed, the
# tree keeps its layout below include/haiku_kits (the headers include each
# other as <../os/...>).
foreach(dir IN ITEMS build build/os build/os/kernel build/os/storage build/os/support)
    target_include_directories(libhaiku_kits PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/headers/${dir}>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/haiku_kits/${dir}>")
endforeach()
target_include_directories(libhaiku_kits PRIVATE
    headers/build/private
    headers/build/private/interface
    headers/build/private/kernel
    headers/build/private/storage
    headers/build/private/support
    headers/build/private/system
    src/build/libroot
    src/kits/storage)

# libroot's own sources: no remapping of the file descriptor functions
# (_HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS, as in src/build/libroot/Jamfile),
# and errors.cpp is the error mapper itself.
set_source_files_properties(${libhaiku_kits_libroot_sources} PROPERTIES
    COMPILE_DEFINITIONS "_HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS=1")
set_property(SOURCE src/build/libroot/errors.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS BUILDING_HAIKU_ERROR_MAPPER=1)

find_package(Threads REQUIRED)
target_link_libraries(libhaiku_kits PUBLIC Threads::Threads)

# --- Installation and package export -------------------------------------------
install(TARGETS libhaiku_kits EXPORT libhaiku_kits-targets)
install(DIRECTORY headers/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/haiku_kits)
install(EXPORT libhaiku_kits-targets
    NAMESPACE haiku_kits::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libhaiku_kits)
configure_package_config_file(cmake/libhaiku_kits-config.cmake.in
    ${PROJECT_BINARY_DIR}/libhaiku_kits-config.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libhaiku_kits)
write_basic_package_version_file(${PROJECT_BINARY_DIR}/libhaiku_kits-config-version.cmake
    COMPATIBILITY SameMajorVersion)
install(FILES
        ${PROJECT_BINARY_DIR}/libhaiku_kits-config.cmake
        ${PROJECT_BINARY_DIR}/libhaiku_kits-config-version.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libhaiku_kits)

# --- Functional tests -------------------------------------------------------------
if(BUILD_TESTING AND LIBHAIKU_KITS_BUILD_TESTS)
    add_subdirectory(tests)
endif()
