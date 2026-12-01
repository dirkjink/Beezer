# The part of Beezer without windows: the archivers and what they need, as a
# static library (NewGUI port). The archivers were add-ons loaded with
# load_add_on(); here they are linked in, Archivers.cpp lists them.

set(beezerSource "${CMAKE_CURRENT_LIST_DIR}")

add_library(beezer_core STATIC
    ${beezerSource}/AppUtils/AppUtils.cpp
    ${beezerSource}/ArchiveEntry/ArchiveEntry.cpp
    ${beezerSource}/Archiver/Archiver.cpp
    ${beezerSource}/Archiver/Archivers.cpp
    ${beezerSource}/HashTable/HashTable.cpp
    ${beezerSource}/ListEntry/ListEntry.cpp
    ${beezerSource}/PipeMgr/PipeMgr.cpp
    ${beezerSource}/BZipArchiver/BZipArchiver.cpp
    ${beezerSource}/GZipArchiver/GZipArchiver.cpp
    ${beezerSource}/LhaArchiver/LhaArchiver.cpp
    ${beezerSource}/RarArchiver/RarArchiver.cpp
    ${beezerSource}/TarArchiver/TarArchiver.cpp
    ${beezerSource}/XzArchiver/XzArchiver.cpp
    ${beezerSource}/ZipArchiver/ZipArchiver.cpp
    ${beezerSource}/z7Archiver/z7Archiver.cpp)
add_library(beezer::core ALIAS beezer_core)

target_include_directories(beezer_core PUBLIC
    ${beezerSource}/AppUtils
    ${beezerSource}/ArchiveEntry
    ${beezerSource}/Archiver
    ${beezerSource}/HashTable
    ${beezerSource}/ListEntry
    ${beezerSource}/PipeMgr
    ${beezerSource}/Shared
    # MsgConstants.h, for kErrorString
    ${beezerSource}/Beezer)
target_link_libraries(beezer_core PUBLIC
    beezer::haiku_kits
    ngui::ngui)
target_include_directories(beezer_core PRIVATE
    ${beezerSource}/BZipArchiver
    ${beezerSource}/GZipArchiver
    ${beezerSource}/LhaArchiver
    ${beezerSource}/RarArchiver
    ${beezerSource}/TarArchiver
    ${beezerSource}/XzArchiver
    ${beezerSource}/ZipArchiver
    ${beezerSource}/z7Archiver)
beezer_configure_target(beezer_core)
