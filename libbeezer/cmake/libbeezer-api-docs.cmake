# The code reference with Doxygen, after NewGUI's NguiApiDocs.cmake: the
# target beezer_api_docs writes HTML to <build>/api/html. Beezer is a program,
# not a library, so the reference covers all of its code (Source/) and
# docs/api (main page); most of the code comes from Haiku's version without
# Doxygen comments, so undocumented elements are listed (EXTRACT_ALL), not
# warned about. Every other Doxygen warning fails the target. Haiku's kits
# (Source/HaikuKits) are Haiku's code, documented by Haiku, and left out.

find_package(Doxygen 1.9.8 REQUIRED)

set(DOXYGEN_PROJECT_NAME "Beezer")
set(DOXYGEN_PROJECT_BRIEF "${PROJECT_DESCRIPTION}")
set(DOXYGEN_PROJECT_NUMBER "${PROJECT_VERSION}")
set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/api")
set(DOXYGEN_GENERATE_LATEX NO)
set(DOXYGEN_FULL_PATH_NAMES YES)
set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}")
set(DOXYGEN_STRIP_FROM_INC_PATH "${PROJECT_SOURCE_DIR}/Source")
set(DOXYGEN_RECURSIVE YES)
set(DOXYGEN_FILE_PATTERNS "*.h" "*.cpp" "*.dox")
set(DOXYGEN_EXCLUDE "${PROJECT_SOURCE_DIR}/Source/HaikuKits")
set(DOXYGEN_EXCLUDE_PATTERNS "*/docs/*.html")
set(DOXYGEN_EXTRACT_ALL YES)
set(DOXYGEN_EXTRACT_PRIVATE YES)
set(DOXYGEN_EXTRACT_STATIC YES)
set(DOXYGEN_SOURCE_BROWSER YES)
set(DOXYGEN_WARN_IF_UNDOCUMENTED NO)
set(DOXYGEN_WARN_IF_DOC_ERROR YES)
set(DOXYGEN_WARN_AS_ERROR FAIL_ON_WARNINGS)
set(DOXYGEN_QUIET YES)
# The tab width of Haiku's sources
set(DOXYGEN_TAB_SIZE 4)
# No Graphviz graphs: the same pages whether dot is installed or not (and
# MainWindow's include graph is too large for one).
set(DOXYGEN_HAVE_DOT NO)
# Reproducible output: no generation date in the page footers.
set(DOXYGEN_TIMESTAMP NO)

doxygen_add_docs(beezer_api_docs
    "${PROJECT_SOURCE_DIR}/docs/api"
    "${PROJECT_SOURCE_DIR}/Source"
    COMMENT "Generating the code reference with Doxygen")
