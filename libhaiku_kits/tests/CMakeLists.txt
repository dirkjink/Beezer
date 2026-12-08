# Functional tests of libhaiku_kits: Haiku's kits under Linux as Beezer uses
# them, and that their headers live beside NewGUI's. In-tree (via
# add_subdirectory) or standalone against an installed libhaiku_kits:
#   cmake -S libhaiku_kits/tests -B build/haiku_kits-tests -DCMAKE_PREFIX_PATH=<install-prefix>
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
        "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()
project(libhaiku_kits-tests LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
# In-tree the targets already exist; standalone they come from the packages.
if(NOT TARGET haiku_kits::haiku_kits)
    find_package(libhaiku_kits 0.9 CONFIG REQUIRED)
endif()
if(NOT TARGET ngui::ngui)
    find_package(libngui CONFIG REQUIRED)
endif()
find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

# One executable per test file: libhaiku_kits-tests.<Name> from <Name>Test.cpp.
# CoexistenceTest includes NewGUI's headers beside the kits'.
foreach(test IN ITEMS Coexistence FindDirectory List Storage String Thread)
    set(target libhaiku_kits-tests.${test})
    add_executable(${target} ${test}Test.cpp)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${target} PRIVATE haiku_kits::haiku_kits GTest::gtest_main)
    if(test STREQUAL "Coexistence")
        target_link_libraries(${target} PRIVATE ngui::ngui)
    endif()
    gtest_discover_tests(${target} DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 120)
endforeach()
