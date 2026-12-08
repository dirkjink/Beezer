# Installing Beezer (cmake --install --component beezer), the layout of a Linux distribution:
#
#   bin/beezer                                      the program
#   share/beezer/{icons/beezer,icons/haiku,images,docs}
#                                                   what it loads
#   share/applications/<app id>.desktop             the menu entry, the archive types it opens
#   share/metainfo/<app id>.metainfo.xml            AppStream (software centers)
#   share/icons/hicolor/scalable/apps/<app id>.svg  its icon
#   share/doc/beezer/licenses/                      the licenses of everything in it
#
# The program finds share/beezer relative to itself (BitmapPool::data_directory()), so the
# installation works under any prefix and can be moved; the release's program archive is this
# installation (.github/scripts/release-assets.sh). Every rule is in the component beezer: the
# workspace's libraries install their headers and CMake packages as well, which the program
# does not need.

# share/doc/beezer: GNUInstallDirs names it after the project.
include(GNUInstallDirs)

set(beezer_data_dir "${CMAKE_INSTALL_DATADIR}/beezer")
# The way from the program to its data: relative when both directories are, so the prefix can
# change at install time (cmake --install --prefix); absolute otherwise
if(IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}" OR IS_ABSOLUTE "${CMAKE_INSTALL_DATADIR}")
    set(beezer_data_from_program "${CMAKE_INSTALL_FULL_DATADIR}/beezer")
else()
    file(RELATIVE_PATH beezer_data_from_program "/prefix/${CMAKE_INSTALL_BINDIR}" "/prefix/${beezer_data_dir}")
endif()
target_compile_definitions(beezer_objects PUBLIC BEEZER_DATA_FROM_PROGRAM="${beezer_data_from_program}")

install(TARGETS beezer RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT beezer)

# What the program loads, as the build puts it beside the program (CMakeLists.txt)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/icons/beezer/"
    DESTINATION "${beezer_data_dir}/icons/beezer" COMPONENT beezer
    FILES_MATCHING PATTERN "*.svg")
install(DIRECTORY "${beezer_newgui_dir}/libngui/data/icons/haiku/svg/"
    DESTINATION "${beezer_data_dir}/icons/haiku" COMPONENT beezer)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/images/" DESTINATION "${beezer_data_dir}/images" COMPONENT beezer)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/docs/" DESTINATION "${beezer_data_dir}/docs" COMPONENT beezer)

# The desktop integration (data/desktop/README.md); the AppStream metadata names this version,
# released on the day of the sources (beezer_build_date follows SOURCE_DATE_EPOCH)
configure_file("${PROJECT_SOURCE_DIR}/data/desktop/${BEEZER_APP_ID}.metainfo.xml.in"
    "${PROJECT_BINARY_DIR}/${BEEZER_APP_ID}.metainfo.xml" @ONLY)
install(FILES "${PROJECT_SOURCE_DIR}/data/desktop/${BEEZER_APP_ID}.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" COMPONENT beezer)
install(FILES "${PROJECT_BINARY_DIR}/${BEEZER_APP_ID}.metainfo.xml"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo" COMPONENT beezer)
install(FILES "${PROJECT_SOURCE_DIR}/data/desktop/${BEEZER_APP_ID}.svg"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps" COMPONENT beezer)

# The licenses of everything in the program: Beezer's, NewGUI's with its fonts, Haiku's kits and
# icons, OpenTracker's RegExp, and the vcpkg ports' (their copyright files; not vcpkg's own
# helper ports, pkgconf and GoogleTest, which build but do not ship)
set(beezer_license_dir "${CMAKE_INSTALL_DOCDIR}/licenses")
install(FILES "${BEEZER_WORKSPACE_DIR}/LICENSE"
    DESTINATION "${beezer_license_dir}" RENAME Beezer.txt COMPONENT beezer)
install(FILES "${beezer_newgui_dir}/LICENSE"
    DESTINATION "${beezer_license_dir}" RENAME NewGUI.txt COMPONENT beezer)
install(FILES "${beezer_newgui_dir}/libngui/data/fonts/OFL.txt"
    DESTINATION "${beezer_license_dir}" RENAME NewGUI-fonts-Noto.txt COMPONENT beezer)
install(FILES "${beezer_newgui_dir}/libngui/data/fonts/LICENSE-Liberation.txt"
    DESTINATION "${beezer_license_dir}" RENAME NewGUI-fonts-Liberation.txt COMPONENT beezer)
install(FILES "${BEEZER_WORKSPACE_DIR}/libhaiku_kits/License.md"
    DESTINATION "${beezer_license_dir}" RENAME Haiku.md COMPONENT beezer)
install(FILES "${PROJECT_SOURCE_DIR}/beezer/RegExString/License.txt"
    DESTINATION "${beezer_license_dir}" RENAME OpenTracker.txt COMPONENT beezer)
# vcpkg installs the ports while CMake configures (manifest mode), so they are there to list
file(GLOB beezer_port_copyrights
    "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/copyright")
foreach(copyright IN LISTS beezer_port_copyrights)
    get_filename_component(port "${copyright}" DIRECTORY)
    get_filename_component(port "${port}" NAME)
    if(port MATCHES "^vcpkg-" OR port STREQUAL "pkgconf" OR port STREQUAL "gtest")
        continue()
    endif()
    install(FILES "${copyright}" DESTINATION "${beezer_license_dir}/vcpkg" RENAME "${port}.txt" COMPONENT beezer)
endforeach()
