#pragma once
#include <FreeInkUICore.h>

// Shared look of panels that rise from the bottom edge (ThemeMetrics::optionSheet).
inline constexpr int16_t SHEET_SIDE_PADDING = 24;
inline constexpr int16_t SHEET_CONTENT_TOP = 44;

// The rule along the top edge and the handle below it.
inline void drawSheetFrame(freeink::ui::DrawTarget& target, const freeink::ui::Rect rect) {
  namespace fui = freeink::ui;
  constexpr int16_t HANDLE_TOP = 18;
  constexpr int16_t HANDLE_WIDTH = 72;
  constexpr int16_t HANDLE_HEIGHT = 5;
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  target.fill(fui::Rect{rect.x, rect.y, rect.width, 2}, ink);
  target.fill(fui::makeRect(rect.x + (rect.width - HANDLE_WIDTH) / 2, rect.y + HANDLE_TOP, HANDLE_WIDTH, HANDLE_HEIGHT),
              ink, 2);
}
