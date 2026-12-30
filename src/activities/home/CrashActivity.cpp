#include "CrashActivity.h"

#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalSystem.h>
#include <I18n.h>

#include <algorithm>
#include <iterator>
#include <string>

#include "components/MessagePage.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/messageIcons.h"
#include "fontIds.h"

void CrashActivity::onEnter() {
  Activity::onEnter();

  panicMessage = HalSystem::getPanicInfo(false);
  if (panicMessage.empty()) {
    panicMessage = tr(STR_CRASH_NO_REASON);
  }

  requestUpdateAndWait();
}

void CrashActivity::loop() {
  int x = 0;
  int y = 0;
  if (mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y)) {
    finish();
  }
}

void CrashActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto contentWidth = pageWidth - 2 * metrics.contentSidePadding;
  const auto x = metrics.contentSidePadding;
  const auto lineHeight = renderer.getLineHeight(UI_10_FONT_ID);

  // Crash report is a dead end, not a pushed screen: no back button.
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_CRASH_TITLE), nullptr,
                 false);

  if (metrics.messagePages) {
    renderPage();
    return;
  }

  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;

  auto descLines = renderer.wrappedText(UI_10_FONT_ID, tr(STR_CRASH_DESCRIPTION), contentWidth, 10);
  for (const auto& line : descLines) {
    renderer.drawText(UI_10_FONT_ID, x, y, line.c_str());
    y += lineHeight;
  }

  y += metrics.verticalSpacing * 2;
  renderer.drawText(UI_10_FONT_ID, x, y, tr(STR_CRASH_REASON));
  y += lineHeight + metrics.verticalSpacing;

  auto panicLines = renderer.wrappedText(UI_10_FONT_ID, panicMessage.c_str(), contentWidth, 5);
  for (const auto& line : panicLines) {
    renderer.drawText(UI_10_FONT_ID, x, y, line.c_str());
    y += lineHeight;
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}

void CrashActivity::renderPage() const {
  namespace fui = freeink::ui;
  constexpr int SIDE = message_page::SIDE_PADDING;
  constexpr int ICON_TOP = 12;
  constexpr int TEXT_GAP = 10;
  constexpr int BOX_GAP = 24;
  constexpr int BOX_PADDING = 16;
  constexpr int FACT_GAP = 12;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = UITheme::getInstance().getHeaderRect(renderer, true, false);
  const int x = safe.x + SIDE;
  const int width = safe.width - 2 * SIDE;
  const auto style = [](const fui::FontId font, const uint8_t maxLines) {
    fui::TextStyle text;
    text.font = font;
    text.maxLines = maxLines;
    return text;
  };
  const auto draw = [&](const int left, const int top, const int room, const char* text, const fui::TextStyle& look) {
    const int height = fui::measureWrappedText(target, text, look, fui::clampI16(room)).height;
    target.text(fui::makeRect(left, top, room, height), text, look);
    return top + height;
  };

  const freeink::Icon& icon = icon_message_error_64;
  int y = header.y + header.height + ICON_TOP;
  target.bitmap(fui::makeRect(x, y, icon.w, icon.h), fui::bitmapFromIcon(icon), fui::BitmapMode::Center);
  y = draw(x, y + icon.h + TEXT_GAP, width, tr(STR_CRASH_HEADING), style(fui::GfxRendererTarget::FONT_TITLE, 3));
  y = draw(x, y + TEXT_GAP, width, tr(STR_CRASH_DESCRIPTION), style(FONT_LIST_LABEL, 5));

  const std::string reasonLabel = message_page::withoutTrailingColon(tr(STR_CRASH_REASON));
  const std::pair<const char*, const char*> facts[] = {{reasonLabel.c_str(), panicMessage.c_str()},
                                                       {tr(STR_VERSION), CROSSPOINT_VERSION}};
  const int boxTop = y + BOX_GAP;
  y = boxTop + BOX_PADDING;
  for (size_t i = 0; i < std::size(facts); ++i) {
    if (i > 0) y += FACT_GAP;
    y = draw(x + BOX_PADDING, y, width - 2 * BOX_PADDING, facts[i].first, style(FONT_LIST_DETAIL, 1));
    y = draw(x + BOX_PADDING, y + 2, width - 2 * BOX_PADDING, facts[i].second, style(monoFontFor(facts[i].second), 5));
  }
  target.stroke(fui::makeRect(x, boxTop, width, y + BOX_PADDING - boxTop), fui::Paint::solid(fui::Color::Black), 2,
                static_cast<uint8_t>(UITheme::getInstance().getMetrics().controlRadius));

  if (mappedInput.hasTouch()) {
    message_page::drawButton(
        target,
        fui::makeRect(x, safe.y + safe.height - SIDE - message_page::BUTTON_HEIGHT, width, message_page::BUTTON_HEIGHT),
        tr(STR_CRASH_CONTINUE), true, false);
  }
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
