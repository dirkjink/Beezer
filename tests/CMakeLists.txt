find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(beezer_tests
    HaikuKits/CoexistenceTest.cpp
    HaikuKits/FindDirectoryTest.cpp
    HaikuKits/ListTest.cpp
    HaikuKits/StorageTest.cpp
    HaikuKits/StringTest.cpp
    HaikuKits/TempDirectory.h)
target_link_libraries(beezer_tests PRIVATE
    beezer::haiku_kits
    ngui::ngui
    GTest::gtest_main)
beezer_configure_target(beezer_tests)
gtest_discover_tests(beezer_tests)
