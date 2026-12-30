#include <gtest/gtest.h>

#include "components/LibraryPageLayout.h"

namespace {
using namespace library_page;

constexpr int CONTENT_TOP = 164;
constexpr int FOOTER = 56;

Rect area(const int width, const int height, const int hints = 0) {
  return freeink::ui::makeRect(0, CONTENT_TOP, width, height - CONTENT_TOP - FOOTER - hints);
}

void expectRect(const Rect& r, const int x, const int y, const int w, const int h) {
  EXPECT_EQ(r.x, x);
  EXPECT_EQ(r.y, y);
  EXPECT_EQ(r.width, w);
  EXPECT_EQ(r.height, h);
}

TEST(LibraryPageLayout, MatchesTheDesignAt480x800) {
  const Layout list = compute(area(480, 800), View::List);
  EXPECT_EQ(list.slots, 6);
  expectRect(list.slot(0), 12, 164, 456, 80);
  expectRect(list.slot(5), 12, 164 + 5 * 84, 456, 80);
  expectRect(list.cover(0), 22, 171, 44, 66);

  const Layout small = compute(area(480, 800), View::Grid3x2);
  EXPECT_EQ(small.slots, 6);
  expectRect(small.cover(0), 18, 168, 136, 204);
  expectRect(small.cover(2), 326, 168, 136, 204);
  expectRect(small.cover(3), 18, 428, 136, 204);
  EXPECT_FALSE(small.authors);

  const Layout large = compute(area(480, 800), View::Grid2x2);
  EXPECT_EQ(large.slots, 4);
  expectRect(large.cover(0), 72, 168, 148, 222);
  expectRect(large.cover(3), 260, 168 + 286, 148, 222);
  EXPECT_TRUE(large.authors);
}

TEST(LibraryPageLayout, SlotsStayInsideTheirAreaAndApart) {
  constexpr int SIZES[][2] = {{480, 800}, {528, 792}, {540, 960}, {758, 1024}, {960, 540}};
  for (const auto& size : SIZES) {
    for (const int hints : {0, 40}) {
      for (const View view : {View::List, View::Grid3x2, View::Grid2x2}) {
        const Rect bounds = area(size[0], size[1], hints);
        const Layout layout = compute(bounds, view);
        ASSERT_LE(layout.slots, layout.grid() ? MAX_GRID_BOOKS : MAX_BOOKS);
        const int caption = layout.grid() ? layout.captionHeight() : 0;
        for (int i = 0; i < layout.slots; ++i) {
          const Rect slot = layout.slot(i);
          EXPECT_GE(slot.x, bounds.x);
          EXPECT_LE(slot.right(), bounds.right());
          EXPECT_LE(slot.bottom() + caption, bounds.bottom()) << size[0] << "x" << size[1];
          if (i >= layout.columns) EXPECT_GE(slot.y, layout.slot(i - layout.columns).bottom() + caption);
        }
        if (layout.columns > 1) {
          EXPECT_LE(layout.captionWidth, layout.columnPitch);
        }
      }
    }
  }
}

TEST(LibraryPageLayout, ScrollingStopsOnWholePages) {
  // 14 books on pages of 6. ListNav never scrolls past 14 - 6 = 8.
  EXPECT_EQ(pageTop(0, 14, 6), 0);
  EXPECT_EQ(pageTop(6, 14, 6), 6);
  EXPECT_EQ(pageTop(8, 14, 6), 12);
  EXPECT_EQ(pageTop(2, 8, 6), 6);
  EXPECT_EQ(pageTop(6, 12, 6), 6);
  EXPECT_EQ(pageTop(0, 4, 6), 0);
  EXPECT_EQ(pageTop(0, 0, 6), 0);
  // Another view: the page that holds the old first book.
  EXPECT_EQ(pageTop(6, 14, 4), 4);
  EXPECT_EQ(pageCount(14, 6), 3);
  EXPECT_EQ(pageCount(12, 6), 2);
  EXPECT_EQ(pageCount(0, 6), 1);
}

TEST(LibraryPageLayout, SwitchRemembersTheGridSize) {
  uint8_t stored = 0;
  EXPECT_EQ(viewFrom(stored), View::Grid3x2);
  stored = withView(stored, View::Grid2x2);
  EXPECT_EQ(viewFrom(stored), View::Grid2x2);
  stored = withView(stored, View::List);
  EXPECT_EQ(viewFrom(stored), View::List);
  EXPECT_EQ(viewFrom(stored & ~STORED_LIST), View::Grid2x2);
}

}  // namespace
