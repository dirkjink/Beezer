# API reference of libbeezer with Doxygen: the target libbeezer_api_docs writes
# HTML to <build>/api/html. Input are the public headers, the generated ones
# in the build directory included (version.hpp), and the main page in
# docs/libbeezer.dox. Every Doxygen warning fails the target, an undocumented
# element of the public API included, so the reference stays complete
# (CONVENTION.md, section 8). Included by the package's CMakeLists.txt with
# LIBBEEZER_BUILD_API_DOCS. Taken from the template cmake-canonical; it
# replaces Beezer's reference of all its code, which listed the undocumented
# code of Haiku's version (EXTRACT_ALL).

find_package(Doxygen 1.9.8 REQUIRED)

set(DOXYGEN_PROJECT_NAME "libbeezer")
set(DOXYGEN_PROJECT_NUMBER "${PROJECT_VERSION}")
set(DOXYGEN_PROJECT_BRIEF "${PROJECT_DESCRIPTION}")
set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/api")
set(DOXYGEN_GENERATE_LATEX NO)
# Include paths as a consumer writes them: <libbeezer/archiver.hpp>.
set(DOXYGEN_FULL_PATH_NAMES YES)
set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}")
set(DOXYGEN_STRIP_FROM_INC_PATH ${DOXYGEN_STRIP_FROM_PATH})
set(DOXYGEN_RECURSIVE YES)
set(DOXYGEN_FILE_PATTERNS "*.hpp" "*.dox")
# Not part of the supported API: the headers of the archivers (file set
# private, never installed; the program reaches them through archivers.hpp)
# and private/, the helpers of the tests and fuzz targets.
set(DOXYGEN_EXCLUDE "${PROJECT_SOURCE_DIR}/libbeezer/archivers"
    "${PROJECT_SOURCE_DIR}/libbeezer/private")
set(DOXYGEN_EXTRACT_ALL NO)
set(DOXYGEN_WARN_IF_UNDOCUMENTED YES)
# msg_constants.hpp documents its field names as one group
set(DOXYGEN_DISTRIBUTE_GROUP_DOC YES)
set(DOXYGEN_WARN_AS_ERROR FAIL_ON_WARNINGS)
set(DOXYGEN_QUIET YES)
# The tab width of Haiku's sources
set(DOXYGEN_TAB_SIZE 4)
# The export macro is noise in a signature: expanded to nothing.
set(DOXYGEN_ENABLE_PREPROCESSING YES)
set(DOXYGEN_MACRO_EXPANSION YES)
set(DOXYGEN_EXPAND_ONLY_PREDEF YES)
set(DOXYGEN_PREDEFINED "LIBBEEZER_EXPORT=")
# Reproducible output: no generation date in the page footers, and no
# graphs, which would depend on whether Graphviz happens to be installed.
set(DOXYGEN_TIMESTAMP NO)
set(DOXYGEN_HAVE_DOT NO)

# The source directory is searched for *.hpp only: the sources and unit
# tests sit next to the headers (P1204R0). Of the generated headers only
# version.hpp is documented; export.hpp is written by CMake
# (GenerateExportHeader) and holds no API of its own.
doxygen_add_docs(libbeezer_api_docs
    "${PROJECT_SOURCE_DIR}/docs/libbeezer.dox"
    "${PROJECT_SOURCE_DIR}/libbeezer"
    "${PROJECT_BINARY_DIR}/libbeezer/version.hpp"
    COMMENT "Generating the libbeezer API reference with Doxygen")
