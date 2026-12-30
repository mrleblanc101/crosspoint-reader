#pragma once

#include <algorithm>

// Step (from 0, of `count`) under a touch at `permille` of a slider's width. The
// thumb stays inside the track, so its centre, not the track's edges, marks the
// first and the last step.
constexpr int sliderStepAt(const int permille, const int trackWidth, const int thumbWidth, const int count) {
  if (count <= 1 || trackWidth <= thumbWidth) return 0;
  const int room = trackWidth - thumbWidth;
  const int x = std::clamp(trackWidth * std::clamp(permille, 0, 1000) / 1000 - thumbWidth / 2, 0, room);
  return (x * (count - 1) + room / 2) / room;
}

// Left edge of the thumb for `step`, measured from the track's.
constexpr int sliderThumbX(const int step, const int trackWidth, const int thumbWidth, const int count) {
  const int last = std::max(1, count - 1);
  return std::max(0, trackWidth - thumbWidth) * std::clamp(step, 0, last) / last;
}
