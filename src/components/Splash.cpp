#include "Splash.h"

#include <I18n.h>

#include "UITheme.h"
#include "fontIds.h"
#include "images/Logo120.h"

void drawSplash(const GfxRenderer& renderer, const char* line, const char* footer) {
  constexpr int LOGO_SIZE = 120;
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  if (!UITheme::getInstance().getMetrics().accentFonts) {
    renderer.drawImage(Logo120, (width - LOGO_SIZE) / 2, (height - LOGO_SIZE) / 2, LOGO_SIZE, LOGO_SIZE);
    renderer.drawCenteredText(UI_10_FONT_ID, height / 2 + 70, tr(STR_CROSSPOINT), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(SMALL_FONT_ID, height / 2 + 95, line);
    if (footer) renderer.drawCenteredText(SMALL_FONT_ID, height - 30, footer);
    return;
  }

  constexpr int NAME_GAP = 24;
  constexpr int LINE_GAP = 8;
  constexpr int BLOCK_HEIGHT = 214;
  constexpr int FOOTER_MARGIN = 24;
  int y = (height - BLOCK_HEIGHT) / 2 - 7;
  renderer.drawImage(Logo120, (width - LOGO_SIZE) / 2, y, LOGO_SIZE, LOGO_SIZE);
  y += LOGO_SIZE + NAME_GAP;
  const int titleFont = UITheme::titleFontId();
  renderer.drawCenteredText(titleFont, y, tr(STR_CROSSPOINT), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(titleFont) + LINE_GAP;
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);
  if (footer) {
    const int font = UITheme::statusFontId();
    renderer.drawCenteredText(font, height - FOOTER_MARGIN - renderer.getLineHeight(font), footer);
  }
}
