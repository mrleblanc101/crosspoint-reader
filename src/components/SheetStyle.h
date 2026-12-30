#pragma once
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>

#include "components/SliderMath.h"
#include "components/UITheme.h"

// Shared look of panels that rise from the bottom edge (ThemeMetrics::optionSheet).
inline constexpr int16_t SHEET_SIDE_PADDING = 24;
inline constexpr int16_t SHEET_CONTENT_TOP = 44;

// Darkens the page beside a sheet. Safe to repeat over the same frame: the
// pattern only ever touches the same pixels.
inline void darkenPage(const GfxRenderer& renderer, const int x, const int y, const int width, const int height) {
  // Night mode inverts the output, where added ink would lighten the screen.
  const auto mode = display.isInverted() ? GfxRenderer::DitherMode::ThinInk : GfxRenderer::DitherMode::PreserveInk;
  renderer.fillRectDither(x, y, width, height, Color::DarkGray, mode);
}

// Darkens the screen above a sheet that starts at `sheetTop`, up to the panel's
// edges but clear of any button hints.
inline void drawSheetScrim(const GfxRenderer& renderer, const int sheetTop, const bool hasButtonHints = true) {
  auto& theme = UITheme::getInstance();
  const Rect content = theme.getContentArea(renderer);
  const Rect safe = theme.getScreenSafeArea(renderer, hasButtonHints, false);
  const int left = safe.x == content.x ? 0 : safe.x;
  const int top = safe.y == content.y ? 0 : safe.y;
  const int right = safe.x + safe.width == content.x + content.width ? renderer.getScreenWidth() : safe.x + safe.width;
  darkenPage(renderer, left, top, right - left, sheetTop - top);
  // The sheet keeps clear of the bezel and the key hints: leave no page showing around it.
  const bool hintsBelow = safe.y + safe.height != content.y + content.height;
  const int bottom = renderer.getScreenHeight() - (hintsBelow ? theme.getMetrics().buttonHintsHeight : 0);
  renderer.fillRect(left, sheetTop, right - left, bottom - sheetTop, false);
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

inline constexpr int16_t SHEET_SLIDER_HEIGHT = 48;
inline constexpr int16_t SHEET_SLIDER_THUMB = 48;
inline constexpr uint8_t SHEET_BUTTON_RADIUS = 10;

// A slider at `step` of `count`: solid ink up to the paper thumb.
inline void drawSheetSlider(freeink::ui::DrawTarget& target, const freeink::ui::Rect track, const int step,
                            const int count) {
  namespace fui = freeink::ui;
  constexpr uint8_t TRACK_RADIUS = 12;
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const int thumbX = track.x + sliderThumbX(step, track.width, SHEET_SLIDER_THUMB, count);
  const fui::Rect thumb = fui::makeRect(thumbX, track.y, SHEET_SLIDER_THUMB, track.height);
  target.fill(fui::makeRect(track.x, track.y, thumb.right() - track.x, track.height), ink, TRACK_RADIUS);
  target.stroke(track, ink, 2, TRACK_RADIUS);
  target.fill(thumb.inset(fui::Insets{2, 2, 2, 2}), fui::Paint::solid(fui::Color::White), SHEET_BUTTON_RADIUS);
}

// Same switch as the theme's lists.
inline void drawSheetSwitch(freeink::ui::DrawTarget& target, const int right, const int centerY, const bool on,
                            const freeink::ui::Paint ink, const freeink::ui::Paint paper) {
  namespace fui = freeink::ui;
  constexpr int WIDTH = 48;
  constexpr int HEIGHT = 26;
  constexpr int KNOB = 18;
  constexpr int INSET = 4;
  const fui::Rect rect = fui::makeRect(right - WIDTH, centerY - HEIGHT / 2, WIDTH, HEIGHT);
  if (on) {
    target.fill(rect, ink, HEIGHT / 2);
  } else {
    target.stroke(rect, ink, 2, HEIGHT / 2);
  }
  target.fill(fui::makeRect(on ? rect.right() - INSET - KNOB : rect.x + INSET, rect.y + INSET, KNOB, KNOB),
              on ? paper : ink, KNOB / 2);
}
