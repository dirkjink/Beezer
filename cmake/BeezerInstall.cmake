# Installing Beezer (cmake --install), the layout of a Linux distribution:
#
#   bin/beezer                                      the program
#   share/beezer/{icons/beezer,icons/haiku,images,docs}
#                                                   what it loads
#   share/applications/<app id>.desktop             the menu entry, the archive types it opens
#   share/metainfo/<app id>.metainfo.xml            AppStream (software centers)
#   share/icons/hicolor/scalable/apps/<app id>.svg  its icon
#   share/doc/beezer/licenses/                      the licenses of everything in it
#
# The program finds share/beezer relative to itself (BitmapPool::DataDirectory()), so the
# installation works under any prefix and can be moved; the release's program archive is this
# installation (.github/scripts/release-assets.sh).

# share/doc/beezer as distributions name it (GNUInstallDirs' default is the project's name).
# NewGUI's package includes GNUInstallDirs first and leaves the cache entry empty, so an empty
# entry gets this default as well; one given on the command line stays.
if(NOT CMAKE_INSTALL_DOCDIR)
    set(CMAKE_INSTALL_DOCDIR "share/doc/beezer" CACHE PATH "Documentation (DATAROOTDIR/doc/beezer)"
        FORCE)
endif()
include(GNUInstallDirs)

set(beezerDataDir "${CMAKE_INSTALL_DATADIR}/beezer")
# The way from the program to its data: relative when both directories are, so the prefix can
# change at install time (cmake --install --prefix); absolute otherwise
if(IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}" OR IS_ABSOLUTE "${CMAKE_INSTALL_DATADIR}")
    set(beezerDataFromProgram "${CMAKE_INSTALL_FULL_DATADIR}/beezer")
else()
    file(RELATIVE_PATH beezerDataFromProgram "/prefix/${CMAKE_INSTALL_BINDIR}" "/prefix/${beezerDataDir}")
endif()
target_compile_definitions(beezer_ui PUBLIC BEEZER_DATA_FROM_PROGRAM="${beezerDataFromProgram}")

install(TARGETS beezer RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

# What the program loads, as the build puts it beside the program (Source/BeezerApp.cmake)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/icons/beezer/"
    DESTINATION "${beezerDataDir}/icons/beezer"
    FILES_MATCHING PATTERN "*.svg")
install(DIRECTORY "${PROJECT_SOURCE_DIR}/external/NewGUI/libngui/data/icons/haiku/svg/"
    DESTINATION "${beezerDataDir}/icons/haiku")
install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/images/" DESTINATION "${beezerDataDir}/images")
install(DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Beezer/docs/" DESTINATION "${beezerDataDir}/docs")

# The desktop integration (data/desktop/README.md); the AppStream metadata names this version,
# released on the day of the sources (beezerBuildDate follows SOURCE_DATE_EPOCH)
configure_file("${PROJECT_SOURCE_DIR}/data/desktop/${BEEZER_APP_ID}.metainfo.xml.in"
    "${PROJECT_BINARY_DIR}/${BEEZER_APP_ID}.metainfo.xml" @ONLY)
install(FILES "${PROJECT_SOURCE_DIR}/data/desktop/${BEEZER_APP_ID}.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES "${PROJECT_BINARY_DIR}/${BEEZER_APP_ID}.metainfo.xml"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
install(FILES "${PROJECT_SOURCE_DIR}/data/desktop/${BEEZER_APP_ID}.svg"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")

# The licenses of everything in the program: Beezer's, NewGUI's with its fonts, Haiku's kits and
# icons, OpenTracker's RegExp, and the vcpkg ports' (their copyright files; not vcpkg's own
# helper ports, pkgconf and GoogleTest, which build but do not ship)
set(beezerLicenseDir "${CMAKE_INSTALL_DOCDIR}/licenses")
install(FILES "${PROJECT_SOURCE_DIR}/Source/License.txt"
    DESTINATION "${beezerLicenseDir}" RENAME Beezer.txt)
install(FILES "${PROJECT_SOURCE_DIR}/external/NewGUI/LICENSE"
    DESTINATION "${beezerLicenseDir}" RENAME NewGUI.txt)
install(FILES "${PROJECT_SOURCE_DIR}/external/NewGUI/libngui/data/fonts/OFL.txt"
    DESTINATION "${beezerLicenseDir}" RENAME NewGUI-fonts-Noto.txt)
install(FILES "${PROJECT_SOURCE_DIR}/external/NewGUI/libngui/data/fonts/LICENSE-Liberation.txt"
    DESTINATION "${beezerLicenseDir}" RENAME NewGUI-fonts-Liberation.txt)
install(FILES "${PROJECT_SOURCE_DIR}/Source/HaikuKits/License.md"
    DESTINATION "${beezerLicenseDir}" RENAME Haiku.md)
install(FILES "${PROJECT_SOURCE_DIR}/Source/Beezer/RegExString/License.txt"
    DESTINATION "${beezerLicenseDir}" RENAME OpenTracker.txt)
# vcpkg installs the ports while CMake configures (manifest mode), so they are there to list
file(GLOB beezerPortCopyrights
    "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/copyright")
foreach(copyright IN LISTS beezerPortCopyrights)
    get_filename_component(port "${copyright}" DIRECTORY)
    get_filename_component(port "${port}" NAME)
    if(port MATCHES "^vcpkg-" OR port STREQUAL "pkgconf" OR port STREQUAL "gtest")
        continue()
    endif()
    install(FILES "${copyright}" DESTINATION "${beezerLicenseDir}/vcpkg" RENAME "${port}.txt")
endforeach()
