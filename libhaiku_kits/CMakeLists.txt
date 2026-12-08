# Haiku's Storage Kit and the parts of its Support Kit that Beezer needs, as
# Haiku builds them for its own tools on Linux (see README.md): the file
# system calls of libroot (_kern_*) on POSIX, attributes as extended
# attributes (xattr), and the classes of src/build/libbe and src/kits on top.

add_library(haiku_kits STATIC
    # libroot for the host (src/build/libroot)
    src/build/libroot/atomic.cpp
    src/build/libroot/byteorder.cpp
    src/build/libroot/errors.cpp
    src/build/libroot/find_directory.cpp
    src/build/libroot/fs.cpp
    src/build/libroot/fs_attr.cpp
    src/build/libroot/fs_descriptors.cpp
    src/build/libroot/misc.cpp
    src/build/libroot/sem.cpp
    src/build/libroot/thread.cpp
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
add_library(beezer::haiku_kits ALIAS haiku_kits)

set(haikuHeaders "${CMAKE_CURRENT_SOURCE_DIR}/headers")

# What the code of Haiku's build tools is compiled with (Haiku's
# build/jam/BuildSetup, HOST_BE_API_*): the compatibility header first, the
# platform and the use of extended attributes. Users of the kits need them
# as well, as the headers depend on them.
target_compile_definitions(haiku_kits PUBLIC
    HAIKU_HOST_PLATFORM_LINUX
    HAIKU_HOST_USE_XATTR
    _GNU_SOURCE
    _FILE_OFFSET_BITS=64
    __STDC_FORMAT_MACROS
    __STDC_LIMIT_MACROS)
# Haiku's type codes are multi-character constants ('PNG ', B_STRING_TYPE),
# in the kits' headers as in Beezer's code; GCC and Clang give them the value
# Haiku expects.
target_compile_options(haiku_kits PUBLIC
    "SHELL:-include ${haikuHeaders}/build/BeOSBuildCompatibility.h"
    -Wno-multichar)
# The compatibility header maps errno and the E* constants to Haiku's error
# codes, as Beezer's code expects them; but it would also turn close(),
# dup2() and the other file descriptor functions into macros for libroot's
# own descriptors, which would redirect the pipes Beezer opens to its
# archivers and every method named like them (std::ofstream::close()).
# Users of the kits get the functions of the system; the kits' own sources
# are compiled as Haiku compiles them.
target_compile_definitions(haiku_kits INTERFACE
    _HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS=1)
target_include_directories(haiku_kits
    PUBLIC
        "${haikuHeaders}/build"
        "${haikuHeaders}/build/os"
        "${haikuHeaders}/build/os/kernel"
        "${haikuHeaders}/build/os/storage"
        "${haikuHeaders}/build/os/support"
    PRIVATE
        "${haikuHeaders}/build/private"
        "${haikuHeaders}/build/private/interface"
        "${haikuHeaders}/build/private/kernel"
        "${haikuHeaders}/build/private/storage"
        "${haikuHeaders}/build/private/support"
        "${haikuHeaders}/build/private/system"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/build/libroot"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/kits/storage")

# libroot's own sources: no remapping of the file descriptor functions
# (_HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS, as in src/build/libroot/Jamfile),
# and errors.cpp is the error mapper itself.
set(librootSources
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
set_source_files_properties(${librootSources} PROPERTIES
    COMPILE_DEFINITIONS "_HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS=1")
set_property(SOURCE src/build/libroot/errors.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS BUILDING_HAIKU_ERROR_MAPPER=1)

find_package(Threads REQUIRED)
target_link_libraries(haiku_kits PUBLIC Threads::Threads)

beezer_configure_target(haiku_kits)
