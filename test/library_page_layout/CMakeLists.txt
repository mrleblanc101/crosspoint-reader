add_executable(LibraryPageLayoutTest LibraryPageLayoutTest.cpp)
target_include_directories(LibraryPageLayoutTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/freeink-sdk/libs/ui/FreeInkUI/include
)
target_link_libraries(LibraryPageLayoutTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(LibraryPageLayoutTest)
