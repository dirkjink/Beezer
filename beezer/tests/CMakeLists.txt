# Functional tests of the program: its installation. InstallationTest runs
# cmake --install on the build tree it belongs to and checks where the files
# go; it asks BitmapPool where the installed program looks for them, so it
# links the program's internals and is built with the program only.
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
        "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()
project(beezer-tests LANGUAGES CXX)

if(NOT TARGET beezer_objects)
    message(STATUS "beezer-tests: the installation test needs the program's build tree, skipped")
    return()
endif()

add_executable(beezer-tests.installation installation/installation_test.cpp)
target_link_libraries(beezer-tests.installation PRIVATE beezer_test_support)
target_compile_definitions(beezer-tests.installation PRIVATE
    # This build, installed with this CMake (the desktop's ID, BEEZER_APP_ID,
    # comes with beezer_objects)
    BEEZER_BINARY_DIR="${beezer_BINARY_DIR}"
    BEEZER_CMAKE_COMMAND="${CMAKE_COMMAND}")
# The test installs the program
add_dependencies(beezer-tests.installation beezer)
gtest_discover_tests(beezer-tests.installation
    DISCOVERY_MODE PRE_TEST
    PROPERTIES TIMEOUT ${beezer_test_timeout})
