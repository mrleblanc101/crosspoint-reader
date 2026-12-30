#pragma once
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>

#include "components/UITheme.h"

// Shared look of panels that rise from the bottom edge (ThemeMetrics::optionSheet).
inline constexpr int16_t SHEET_SIDE_PADDING = 24;
inline constexpr int16_t SHEET_CONTENT_TOP = 44;

// Darkens the screen above a sheet that starts at `sheetTop`, up to the panel's
// edges but clear of any button hints. Safe to repeat over the same frame: the
// pattern only ever touches the same pixels.
inline void drawSheetScrim(const GfxRenderer& renderer, const int sheetTop, const bool hasButtonHints = true) {
  auto& theme = UITheme::getInstance();
  const Rect content = theme.getContentArea(renderer);
  const Rect safe = theme.getScreenSafeArea(renderer, hasButtonHints, false);
  const int left = safe.x == content.x ? 0 : safe.x;
  const int top = safe.y == content.y ? 0 : safe.y;
  const int right = safe.x + safe.width == content.x + content.width ? renderer.getScreenWidth() : safe.x + safe.width;
  // Night mode inverts the output, where added ink would lighten the screen.
  const auto mode = display.isInverted() ? GfxRenderer::DitherMode::ThinInk : GfxRenderer::DitherMode::PreserveInk;
  renderer.fillRectDither(left, top, right - left, sheetTop - top, Color::DarkGray, mode);
}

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
