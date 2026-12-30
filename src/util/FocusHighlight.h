#pragma once

#include <BoardConfig.h>

#include <atomic>

// Touch readers draw no selection highlight: a tap needs none. A direction key or
// remote click brings it back, and a touch hides it at the next repaint (hiding
// alone is not worth a panel refresh). Button readers always show it.
namespace focus_highlight {
namespace detail {
// Written by the input task, read by the render task.
inline std::atomic<bool> keysInUse{false};
}  // namespace detail

inline void onKeys() { detail::keysInUse = true; }
inline void onTouch() { detail::keysInUse = false; }
inline bool visible() { return !BoardConfig::hasTouch() || detail::keysInUse; }
}  // namespace focus_highlight
