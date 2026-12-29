#include <gtest/gtest.h>

#include "components/SwipeHintGeometry.h"

using freeink::ui::ScreenEdge;
using namespace swipe_hint;

TEST(SwipeHint, CentresOnTheFingerAtEachEdge) {
  const Box home = place(ScreenEdge::Bottom, 240, 500, 480, 800);
  EXPECT_EQ(home.x, 168);
  EXPECT_EQ(home.y, 752);
  EXPECT_EQ(home.width, 144);
  EXPECT_EQ(home.height, 48);
  const Box back = place(ScreenEdge::Left, 200, 400, 480, 800);
  EXPECT_EQ(back.x, 0);
  EXPECT_EQ(back.y, 328);
  EXPECT_EQ(back.width, 48);
  EXPECT_EQ(back.height, 144);
  EXPECT_EQ(place(ScreenEdge::Top, 240, 90, 480, 800).y, 0);
}

TEST(SwipeHint, StaysWholeAtTheEndsOfTheEdge) {
  EXPECT_EQ(place(ScreenEdge::Bottom, 0, 700, 480, 800).x, 0);
  EXPECT_EQ(place(ScreenEdge::Bottom, 479, 700, 480, 800).x, 336);
  EXPECT_EQ(place(ScreenEdge::Left, 90, 5, 480, 800).y, 0);
  EXPECT_EQ(place(ScreenEdge::Left, 90, 799, 480, 800).y, 656);
}

TEST(SwipeHint, BumpNarrowsAwayFromTheEdge) {
  for (int row = 1; row < DEPTH; ++row) EXPECT_LE(HALF_WIDTHS[row], HALF_WIDTHS[row - 1]);
  EXPECT_GT(HALF_WIDTHS[0], 60);
  EXPECT_LE(HALF_WIDTHS[0], LENGTH / 2);
  EXPECT_NEAR(HALF_WIDTHS[DEPTH / 2], 36, 1);
  EXPECT_GT(HALF_WIDTHS[DEPTH - 1], 0);
}

TEST(SwipeHint, SlicesStayInsideTheBoxAndStartAtTheEdge) {
  for (const auto edge : {ScreenEdge::Left, ScreenEdge::Right, ScreenEdge::Top, ScreenEdge::Bottom}) {
    const Box box = place(edge, 240, 400, 480, 800);
    for (int row = 0; row < DEPTH; ++row) {
      const Box line = slice(edge, box, row);
      EXPECT_GE(line.x, box.x);
      EXPECT_GE(line.y, box.y);
      EXPECT_LE(line.x + line.width, box.x + box.width);
      EXPECT_LE(line.y + line.height, box.y + box.height);
    }
  }
  EXPECT_EQ(slice(ScreenEdge::Bottom, place(ScreenEdge::Bottom, 240, 0, 480, 800), 0).y, 799);
  EXPECT_EQ(slice(ScreenEdge::Left, place(ScreenEdge::Left, 0, 400, 480, 800), 0).x, 0);
}
