#include <gtest/gtest.h>

#include "components/ScrollBarMath.h"

namespace {
constexpr int TRACK = 600;
}

TEST(ScrollBar, NoBarWhenEverythingFits) {
  EXPECT_EQ(scrollSegment(0, 10, 10, TRACK).length, 0);
  EXPECT_EQ(scrollSegment(0, 10, 3, TRACK).length, 0);
  EXPECT_EQ(scrollSegment(0, 0, 3, TRACK).length, 0);
}

TEST(ScrollBar, TouchesTheEndsAtTheFirstAndLastPosition) {
  for (const int count : {11, 30, 547}) {
    constexpr int VISIBLE = 10;
    const int last = count - VISIBLE;
    EXPECT_EQ(scrollSegment(0, VISIBLE, count, TRACK).offset, 0);
    const auto end = scrollSegment(last, VISIBLE, count, TRACK);
    EXPECT_EQ(end.offset + end.length, TRACK);
    if (last < 2) continue;
    EXPECT_GT(scrollSegment(1, VISIBLE, count, TRACK).offset, 0);
    const auto before = scrollSegment(last - 1, VISIBLE, count, TRACK);
    EXPECT_LT(before.offset + before.length, TRACK);
  }
}

TEST(ScrollBar, LengthIsTheVisibleShareWithAMinimum) {
  EXPECT_EQ(scrollSegment(0, 10, 40, TRACK).length, TRACK / 4);
  EXPECT_EQ(scrollSegment(0, 10, 5000, TRACK).length, 24);
  EXPECT_EQ(scrollSegment(3, 1, 9, 10).length, 10);
}

TEST(ScrollBar, PositionsOutsideTheListStayOnTheTrack) {
  EXPECT_EQ(scrollSegment(-4, 10, 40, TRACK).offset, 0);
  const auto past = scrollSegment(99, 10, 40, TRACK);
  EXPECT_EQ(past.offset + past.length, TRACK);
}
