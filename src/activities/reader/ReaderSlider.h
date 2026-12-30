#pragma once

#include <algorithm>

// Page of a chapter under a touch at `permille` of the page slider's width. The
// thumb stays inside the track, so its centre, not the track's edges, marks the
// first and the last page.
constexpr int readerSliderPage(const int permille, const int trackWidth, const int thumbWidth, const int pageCount) {
  if (pageCount <= 1 || trackWidth <= thumbWidth) return 0;
  const int room = trackWidth - thumbWidth;
  const int x = std::clamp(trackWidth * std::clamp(permille, 0, 1000) / 1000 - thumbWidth / 2, 0, room);
  return (x * (pageCount - 1) + room / 2) / room;
}

// Left edge of the thumb for `page`, measured from the track's.
constexpr int readerSliderThumb(const int page, const int trackWidth, const int thumbWidth, const int pageCount) {
  const int last = std::max(1, pageCount - 1);
  return std::max(0, trackWidth - thumbWidth) * std::clamp(page, 0, last) / last;
}
