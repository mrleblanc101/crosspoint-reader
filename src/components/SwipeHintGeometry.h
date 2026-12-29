#pragma once

#include <FreeInkUICore.h>

#include <algorithm>
#include <array>

// Shape and place of the swipe hint: a bump on the screen edge a swipe started
// from. Plain numbers, so the host tests cover it without a display.
namespace swipe_hint {

constexpr int LENGTH = 144;  // along the edge
constexpr int DEPTH = 48;    // away from the edge

struct Box {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

// Half the bump's width at each step away from the edge. One side of the
// outline is the curve (0, 0) (36, 0) (36, 48) (72, 48) in (along, away).
constexpr std::array<int, DEPTH> makeHalfWidths() {
  std::array<int, DEPTH> widths{};
  for (int row = 0; row < DEPTH; ++row) {
    const double target = (row + 0.5) / DEPTH;
    double low = 0;
    double high = 1;
    for (int step = 0; step < 24; ++step) {
      const double t = (low + high) / 2;
      (t * t * (3 - 2 * t) < target ? low : high) = t;
    }
    const double t = low;
    const double along = 108 * t * (1 - t) + 72 * t * t * t;
    widths[row] = static_cast<int>(LENGTH / 2 - along + 0.5);
  }
  return widths;
}
inline constexpr std::array<int, DEPTH> HALF_WIDTHS = makeHalfWidths();

// The hint is centred on the finger and stays whole at the ends of the edge.
constexpr Box place(const freeink::ui::ScreenEdge edge, const int touchX, const int touchY, const int screenWidth,
                    const int screenHeight) {
  using freeink::ui::ScreenEdge;
  const bool side = edge == ScreenEdge::Left || edge == ScreenEdge::Right;
  const int touch = side ? touchY : touchX;
  const int room = (side ? screenHeight : screenWidth) - LENGTH;
  const int along = std::max(0, std::min(touch - LENGTH / 2, room));
  if (side) return {edge == ScreenEdge::Left ? 0 : screenWidth - DEPTH, along, DEPTH, LENGTH};
  return {along, edge == ScreenEdge::Top ? 0 : screenHeight - DEPTH, LENGTH, DEPTH};
}

// The bump's one-pixel-deep slice `row` steps away from the edge.
constexpr Box slice(const freeink::ui::ScreenEdge edge, const Box& box, const int row) {
  using freeink::ui::ScreenEdge;
  const int half = HALF_WIDTHS[row];
  const int start = LENGTH / 2 - half;
  switch (edge) {
    case ScreenEdge::Left:
      return {box.x + row, box.y + start, 1, 2 * half};
    case ScreenEdge::Right:
      return {box.x + box.width - 1 - row, box.y + start, 1, 2 * half};
    case ScreenEdge::Top:
      return {box.x + start, box.y + row, 2 * half, 1};
    case ScreenEdge::Bottom:
      break;
  }
  return {box.x + start, box.y + box.height - 1 - row, 2 * half, 1};
}

}  // namespace swipe_hint
