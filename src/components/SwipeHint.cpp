#include "SwipeHint.h"

#if CROSSPOINT_SWIPE_HINTS

#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include "SwipeHintGeometry.h"
#include "icons/swipeHintIcons.h"

namespace swipe_hint {
namespace {
using freeink::ui::ScreenEdge;

void drawIcon(GfxRenderer& renderer, const freeink::Icon& icon, const int centerX, const int centerY) {
  constexpr int BOX = 36;  // the largest icon
  const freeink::ui::Rect rect(centerX - BOX / 2, centerY - BOX / 2, BOX, BOX);
  freeink::ui::GfxRendererTarget(renderer).bitmap(rect, freeink::ui::bitmapFromIcon(icon),
                                                  freeink::ui::BitmapMode::Center);
}
}  // namespace

void show(GfxRenderer& renderer, const ScreenEdge edge, const int touchX, const int touchY) {
  const Box box = place(edge, touchX, touchY, renderer.getScreenWidth(), renderer.getScreenHeight());
  const size_t savedBytes = renderer.getRegionByteSize(box.x, box.y, box.width, box.height);
  auto saved = makeUniqueNoThrow<uint8_t[]>(savedBytes);
  if (!saved) {
    LOG_ERR("HINT", "OOM: %zu bytes", savedBytes);
    return;
  }
  // An asynchronous page refresh may still be reading the framebuffer.
  renderer.waitRefreshComplete();
  if (renderer.readFramebufferRegion(box.x, box.y, box.width, box.height, saved.get(), savedBytes) == 0) return;

  for (int row = 0; row < DEPTH; ++row) {
    const Box line = slice(edge, box, row);
    renderer.fillRectDither(line.x, line.y, line.width, line.height, Color::LightGray);
  }
  // Icon centres sit over the thick part of the bump.
  switch (edge) {
    case ScreenEdge::Bottom:
      drawIcon(renderer, icon_hint_home_28, box.x + 72, box.y + 25);
      break;
    case ScreenEdge::Left:
      drawIcon(renderer, icon_hint_back_36, box.x + 22, box.y + 72);
      break;
    case ScreenEdge::Top:
      drawIcon(renderer, icon_hint_control_28, box.x + 72, box.y + 23);
      break;
    case ScreenEdge::Right:
      break;  // No action starts from the right edge.
  }
  renderer.displayWindow(box.x, box.y, box.width, box.height);
  renderer.writeFramebufferRegion(box.x, box.y, box.width, box.height, saved.get());
}

}  // namespace swipe_hint

#endif
