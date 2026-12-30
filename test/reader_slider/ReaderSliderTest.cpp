#include <gtest/gtest.h>

#include "activities/reader/ReaderSlider.h"

namespace {
constexpr int TRACK = 324;
constexpr int THUMB = 48;

int touchPermille(const int x) { return (x * 1000 + TRACK / 2) / TRACK; }
}  // namespace

TEST(ReaderSlider, EndsReachTheFirstAndTheLastPage) {
  for (const int pages : {2, 15, 83, 900}) {
    EXPECT_EQ(readerSliderPage(0, TRACK, THUMB, pages), 0);
    EXPECT_EQ(readerSliderPage(1000, TRACK, THUMB, pages), pages - 1);
  }
}

TEST(ReaderSlider, TouchOnTheThumbKeepsThePage) {
  constexpr int PAGES = 25;
  for (int page = 0; page < PAGES; ++page) {
    const int thumb = readerSliderThumb(page, TRACK, THUMB, PAGES);
    EXPECT_EQ(readerSliderPage(touchPermille(thumb + THUMB / 2), TRACK, THUMB, PAGES), page);
  }
}

TEST(ReaderSlider, ThumbStaysInTheTrack) {
  EXPECT_EQ(readerSliderThumb(-3, TRACK, THUMB, 10), 0);
  EXPECT_EQ(readerSliderThumb(99, TRACK, THUMB, 10), TRACK - THUMB);
}

TEST(ReaderSlider, OnePageOrNoRoomStaysOnTheFirstPage) {
  EXPECT_EQ(readerSliderPage(900, TRACK, THUMB, 1), 0);
  EXPECT_EQ(readerSliderPage(900, TRACK, THUMB, 0), 0);
  EXPECT_EQ(readerSliderPage(900, THUMB, THUMB, 20), 0);
  EXPECT_EQ(readerSliderThumb(0, TRACK, THUMB, 0), 0);
}
