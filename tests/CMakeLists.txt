find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(beezer_tests
    Core/AppUtilsTest.cpp
    Core/ArchiverTest.cpp
    HaikuKits/CoexistenceTest.cpp
    HaikuKits/FindDirectoryTest.cpp
    HaikuKits/ListTest.cpp
    HaikuKits/StorageTest.cpp
    HaikuKits/StringTest.cpp
    HaikuKits/ThreadTest.cpp
    HaikuKits/TempDirectory.h)
target_link_libraries(beezer_tests PRIVATE
    beezer::core
    beezer::haiku_kits
    ngui::ngui
    GTest::gtest_main)
beezer_configure_target(beezer_tests)
# a deadlock between Beezer and an archive program ends the test, not the run
gtest_discover_tests(beezer_tests PROPERTIES TIMEOUT 120)
