add_executable(SwipeHintTest SwipeHintTest.cpp)
target_include_directories(SwipeHintTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/freeink-sdk/libs/ui/FreeInkUI/include
)
target_link_libraries(SwipeHintTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SwipeHintTest)
