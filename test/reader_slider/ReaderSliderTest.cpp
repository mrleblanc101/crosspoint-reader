#include <gtest/gtest.h>

#include "components/SliderMath.h"

namespace {
constexpr int TRACK = 324;
constexpr int THUMB = 48;
constexpr int SMALL_THUMB = 12;  // the reader menu's

int touchPermille(const int x) { return (x * 1000 + TRACK / 2) / TRACK; }
}  // namespace

TEST(ReaderSlider, EndsReachTheFirstAndTheLastPage) {
  for (const int pages : {2, 15, 83, 900}) {
    EXPECT_EQ(sliderStepAt(0, TRACK, THUMB, pages), 0);
    EXPECT_EQ(sliderStepAt(1000, TRACK, THUMB, pages), pages - 1);
  }
}

TEST(ReaderSlider, TouchOnTheThumbKeepsThePage) {
  constexpr int PAGES = 25;
  for (const int width : {SMALL_THUMB, THUMB}) {
    for (int page = 0; page < PAGES; ++page) {
      const int thumb = sliderThumbX(page, TRACK, width, PAGES);
      EXPECT_EQ(sliderStepAt(touchPermille(thumb + width / 2), TRACK, width, PAGES), page);
    }
  }
}

TEST(ReaderSlider, ThumbStaysInTheTrack) {
  EXPECT_EQ(sliderThumbX(-3, TRACK, THUMB, 10), 0);
  EXPECT_EQ(sliderThumbX(99, TRACK, THUMB, 10), TRACK - THUMB);
}

TEST(ReaderSlider, OnePageOrNoRoomStaysOnTheFirstPage) {
  EXPECT_EQ(sliderStepAt(900, TRACK, THUMB, 1), 0);
  EXPECT_EQ(sliderStepAt(900, TRACK, THUMB, 0), 0);
  EXPECT_EQ(sliderStepAt(900, THUMB, THUMB, 20), 0);
  EXPECT_EQ(sliderThumbX(0, TRACK, THUMB, 0), 0);
}
