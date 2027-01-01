#pragma once
#include <FreeInkUICore.h>

#include <algorithm>

// Neo's progress bar and scroll bar: two dotted lines, solid where filled.
inline constexpr int DOTTED_TRACK_WIDTH = 3;
inline constexpr int PROGRESS_THUMB = 12;

// Solid for the first `filled` pixels, up to a round thumb as tall as `rect`.
inline void drawProgressTrack(freeink::ui::DrawTarget& target, const freeink::ui::Rect rect, const int filled) {
  namespace fui = freeink::ui;
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const fui::Paint dots = fui::Paint::dither(fui::Color::DarkGray);
  const int y = rect.y + (rect.height - DOTTED_TRACK_WIDTH) / 2;
  target.fill(fui::makeRect(rect.x, y, rect.width, 1), dots);
  target.fill(fui::makeRect(rect.x, y + DOTTED_TRACK_WIDTH - 1, rect.width, 1), dots);
  if (filled > 0) target.fill(fui::makeRect(rect.x, y, filled, DOTTED_TRACK_WIDTH), ink);
  const int thumb = rect.height;
  const int thumbX = std::clamp(filled - thumb / 2, 0, std::max(0, rect.width - thumb));
  target.fill(fui::makeRect(rect.x + thumbX, rect.y, thumb, thumb), ink, static_cast<uint8_t>(thumb / 2));
}

// The same track on its side, solid along `length` pixels from `offset`.
inline void drawScrollTrack(freeink::ui::DrawTarget& target, const int x, const int y, const int height,
                            const int offset, const int length) {
  namespace fui = freeink::ui;
  const fui::Paint dots = fui::Paint::dither(fui::Color::DarkGray);
  target.fill(fui::makeRect(x, y, 1, height), dots);
  target.fill(fui::makeRect(x + DOTTED_TRACK_WIDTH - 1, y, 1, height), dots);
  target.fill(fui::makeRect(x, y + offset, DOTTED_TRACK_WIDTH, length), fui::Paint::solid(fui::Color::Black));
}
