#pragma once
#include <FreeInkUICore.h>

#include <algorithm>
#include <cstdint>

// Where the books of a Library page sit. Every page holds the same number of
// equal slots, so a page number maps straight to its first book. Plain
// arithmetic, covered by host tests.
namespace library_page {

using Rect = freeink::ui::Rect;

enum class View : uint8_t { Grid3x2, Grid2x2, List };

// CrossPointSettings::libraryView: the list bit on top of the grid size, so the
// header's switch returns to the grid the user picked.
inline constexpr uint8_t STORED_SMALL_GRID = 1;  // 2 x 2 instead of 3 x 2
inline constexpr uint8_t STORED_LIST = 2;
inline constexpr uint8_t STORED_COUNT = 4;

constexpr View viewFrom(const uint8_t stored) {
  if (stored & STORED_LIST) return View::List;
  return stored & STORED_SMALL_GRID ? View::Grid2x2 : View::Grid3x2;
}
constexpr uint8_t withView(const uint8_t stored, const View view) {
  if (view == View::List) return stored | STORED_LIST;
  return view == View::Grid2x2 ? STORED_SMALL_GRID : 0;
}

inline constexpr int MAX_GRID_BOOKS = 6;
// The touch table has room for this many rows beside the header, tabs and footer.
inline constexpr int MAX_BOOKS = 12;

inline constexpr int ROW_HEIGHT = 80;
inline constexpr int ROW_PITCH = 84;
inline constexpr int ROW_SIDE = 12;    // screen edge to row
inline constexpr int ROW_PADDING = 8;  // row to cover: covers line up with the back arrow
inline constexpr int ROW_COVER_WIDTH = 44;
inline constexpr int ROW_COVER_HEIGHT = 66;

inline constexpr int CAPTION_GAP = 10;
inline constexpr int TITLE_HEIGHT = 24;
inline constexpr int AUTHOR_HEIGHT = 18;
inline constexpr int RING_SIDE = 10;
inline constexpr int RING_TOP = 8;

struct Layout {
  View view = View::List;
  uint8_t slots = 1;
  uint8_t columns = 1;
  bool authors = false;  // an author line under each grid title
  Rect first{};          // slot 0: a list row, or a grid cover
  int16_t columnPitch = 0;
  int16_t rowPitch = 0;
  int16_t captionWidth = 0;

  bool grid() const { return view != View::List; }
  // The whole list row, or the cover of a grid tile.
  Rect slot(const int index) const {
    return freeink::ui::makeRect(first.x + index % columns * columnPitch, first.y + index / columns * rowPitch,
                                 first.width, first.height);
  }
  Rect cover(const int index) const {
    const Rect rect = slot(index);
    if (grid()) return rect;
    return freeink::ui::makeRect(rect.x + ROW_PADDING, rect.y + (ROW_HEIGHT - ROW_COVER_HEIGHT) / 2, ROW_COVER_WIDTH,
                                 ROW_COVER_HEIGHT);
  }
  int captionHeight() const { return CAPTION_GAP + TITLE_HEIGHT + (authors ? AUTHOR_HEIGHT : 0); }
};

// `area` runs from the tabs to the page footer.
inline Layout compute(const Rect& area, const View view) {
  Layout layout;
  layout.view = view;
  if (view == View::List) {
    layout.slots = static_cast<uint8_t>(std::clamp((area.height + ROW_PITCH - ROW_HEIGHT) / ROW_PITCH, 1, MAX_BOOKS));
    layout.first = freeink::ui::makeRect(area.x + ROW_SIDE, area.y, area.width - 2 * ROW_SIDE, ROW_HEIGHT);
    layout.rowPitch = ROW_PITCH;
    return layout;
  }

  constexpr int ROWS = 2;
  constexpr int TOP = 4;
  const bool large = view == View::Grid2x2;
  // Space from a caption to the next row's cover.
  const int rowGap = large ? 12 : 22;
  const int columns = large ? 2 : 3;
  const int designWidth = large ? 148 : 136;
  const int designGutter = large ? 40 : 18;
  layout.columns = static_cast<uint8_t>(columns);
  layout.slots = static_cast<uint8_t>(columns * ROWS);
  layout.authors = large;

  const int text = ROWS * layout.captionHeight() + (ROWS - 1) * rowGap;
  const float byWidth = static_cast<float>(area.width - 36) / (columns * designWidth + (columns - 1) * designGutter);
  const float byHeight = static_cast<float>(area.height - TOP - text) / (ROWS * designWidth * 1.5f);
  // Panels of the design's size keep its covers; larger ones let them grow.
  const bool designSize = area.width <= 552 && area.bottom() <= 800;
  const float scale = std::min({byWidth, byHeight, designSize ? 1.0f : byWidth});
  const int width = std::max(2, static_cast<int>(designWidth * scale + 0.5f)) / 2 * 2;
  const int height = width * 3 / 2;
  const int gutter = static_cast<int>(designGutter * scale + 0.5f);
  layout.columnPitch = static_cast<int16_t>(width + gutter);
  layout.rowPitch = static_cast<int16_t>(height + layout.captionHeight() + rowGap);
  layout.captionWidth = static_cast<int16_t>(std::min(width + 2 * RING_SIDE - 6, width + gutter - 10));
  const int left = area.x + (area.width - columns * width - (columns - 1) * gutter) / 2;
  layout.first = freeink::ui::makeRect(left, area.y + TOP, width, height);
  return layout;
}

// The first book of the page to show. The viewport position comes from
// fui::ListNav, which stops a scroll at count - slots and so lands inside the
// page before the last one.
inline int pageTop(const int top, const int count, const int slots) {
  if (count <= 0 || slots <= 0) return 0;
  const int last = (count - 1) / slots * slots;
  if (top + slots >= count) return last;
  return std::clamp(top, 0, last) / slots * slots;
}

inline int pageCount(const int count, const int slots) { return std::max(1, (count + slots - 1) / slots); }

}  // namespace library_page
