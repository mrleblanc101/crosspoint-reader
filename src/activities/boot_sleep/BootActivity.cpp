#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "components/Splash.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  renderer.clearScreen();
  drawSplash(renderer, tr(STR_BOOTING), CROSSPOINT_VERSION);
  renderer.displayBuffer();
}
