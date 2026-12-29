#pragma once

#include <BoardConfig.h>
#include <HalDisplay.h>

// Not on the gray-UI board: a hint is a black and white frame, so it would take the grays off the
// screen that stays visible behind the control center.
#define CROSSPOINT_SWIPE_HINTS (FREEINK_CAP_TOUCH && !CROSSPOINT_GRAY_UI)

#if CROSSPOINT_SWIPE_HINTS

#include <FreeInkUICore.h>

class GfxRenderer;

namespace swipe_hint {

// Shows what a swipe from `edge` does (bottom: Home, left: Back, top: control
// center) as a bump under the finger. Blocks for one refresh. The framebuffer
// is left as it was, so the caller must make sure a new frame follows to take
// the hint off the panel. Caller must hold the RenderLock.
void show(GfxRenderer& renderer, freeink::ui::ScreenEdge edge, int touchX, int touchY);

}  // namespace swipe_hint

#endif
