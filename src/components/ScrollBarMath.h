#pragma once

#include <algorithm>

struct ScrollSegment {
  int offset = 0;  // from the top of the track
  int length = 0;  // 0 = everything fits, no bar
};

// The part of a scroll bar that stands for the entries on screen. It touches
// the ends of the track at the first and the last position.
constexpr ScrollSegment scrollSegment(const int first, const int visible, const int count, const int track) {
  constexpr int MIN_LENGTH = 24;
  if (visible <= 0 || count <= visible || track <= 0) return {};
  const int length = std::min(track, std::max(MIN_LENGTH, track * visible / count));
  const int last = count - visible;
  return {(track - length) * std::clamp(first, 0, last) / last, length};
}
