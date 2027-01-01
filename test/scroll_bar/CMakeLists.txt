add_executable(ScrollBarTest ScrollBarTest.cpp)
target_include_directories(ScrollBarTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(ScrollBarTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ScrollBarTest)
