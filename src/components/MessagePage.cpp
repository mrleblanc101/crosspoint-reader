#include "MessagePage.h"

#include <BoardConfig.h>
#include <FreeInkUIIcon.h>

#include <algorithm>

#include "UiAppHelpers.h"
#include "icons/messageIcons.h"

namespace fui = freeink::ui;

namespace {
const freeink::Icon* bitmapOf(const MessageIcon icon) {
  switch (icon) {
    case MessageIcon::Busy:
      return &icon_message_busy_64;
    case MessageIcon::Done:
      return &icon_message_done_64;
    case MessageIcon::Error:
      return &icon_message_error_64;
    case MessageIcon::Question:
      return &icon_message_question_64;
    case MessageIcon::None:
      break;
  }
  return nullptr;
}
}  // namespace

namespace message_page {
void drawContent(fui::DrawTarget& target, const fui::Rect band, const MessagePage& page) {
  constexpr int ICON_GAP = 20;
  constexpr int TEXT_GAP = 10;
  constexpr int MAX_TEXT_WIDTH = 384;

  fui::TextStyle heading;
  heading.font = fui::GfxRendererTarget::FONT_TITLE;
  heading.align = fui::TextAlign::Center;
  heading.maxLines = 3;
  fui::TextStyle body;
  body.font = fui::GfxRendererTarget::FONT_SMALL;
  body.align = fui::TextAlign::Center;
  body.maxLines = 6;

  const int16_t width = fui::clampI16(std::min(band.width - 2 * SIDE_PADDING, MAX_TEXT_WIDTH));
  const bool hasHeading = page.heading && page.heading[0];
  const bool hasBody = page.body && page.body[0];
  const freeink::Icon* const icon = bitmapOf(page.icon);
  const int iconHeight = icon ? icon->h + ICON_GAP : 0;
  const int headingHeight = hasHeading ? fui::measureWrappedText(target, page.heading, heading, width).height : 0;
  const int bodyHeight = hasBody ? fui::measureWrappedText(target, page.body, body, width).height : 0;
  const int gap = hasHeading && hasBody ? TEXT_GAP : 0;

  const int x = band.x + (band.width - width) / 2;
  int y = band.y + std::max(0, (band.height - iconHeight - headingHeight - gap - bodyHeight) / 2);
  if (icon) {
    target.bitmap(fui::makeRect(band.x + (band.width - icon->w) / 2, y, icon->w, icon->h), fui::bitmapFromIcon(*icon),
                  fui::BitmapMode::Center);
    y += iconHeight;
  }
  if (hasHeading) target.text(fui::makeRect(x, y, width, headingHeight), page.heading, heading);
  y += headingHeight + gap;
  if (hasBody) target.text(fui::makeRect(x, y, width, bodyHeight), page.body, body);
}

void drawButton(fui::DrawTarget& target, const fui::Rect rect, const char* label, const bool primary,
                const bool selected) {
  const auto radius = static_cast<uint8_t>(UITheme::getInstance().getMetrics().controlRadius);
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const fui::Paint paper = fui::Paint::solid(fui::Color::White);
  target.fill(rect, selected ? ink : paper, radius);
  if (!selected) {
    target.stroke(rect, ink, 2, radius);
    constexpr int16_t INSET = 5;
    if (primary) {
      target.stroke(rect.inset(fui::Insets{INSET, INSET, INSET, INSET}), ink, 1,
                    static_cast<uint8_t>(std::max(0, radius - INSET)));
    }
  }
  fui::TextStyle style;
  style.align = fui::TextAlign::Center;
  style.font = fui::GfxRendererTarget::FONT_BODY;
  const fui::Rect text = rect.inset(fui::Insets{0, 12, 0, 12});
  if (target.measureText(style.font, label, style).width > text.width) style.font = fui::GfxRendererTarget::FONT_SMALL;
  target.text(text, label, fui::textStyleWithForeground(style, selected ? paper : ink));
}
}  // namespace message_page

bool drawMessagePage(const GfxRenderer& renderer, const MessagePage& page) {
  auto& theme = UITheme::getInstance();
  if (!theme.getMetrics().messagePages) return false;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const Rect safe = theme.getScreenSafeArea(renderer, true, false);
  const Rect header = theme.getHeaderRect(renderer, true, false);
  const int top = std::max(safe.y, header.y + header.height);
  int bottom = safe.y + safe.height;
  if (page.action && BoardConfig::hasTouch()) {
    using namespace message_page;
    bottom -= BUTTON_HEIGHT + SIDE_PADDING;
    drawButton(target, fui::makeRect(safe.x + SIDE_PADDING, bottom, safe.width - 2 * SIDE_PADDING, BUTTON_HEIGHT),
               page.action, true, false);
  }
  message_page::drawContent(target, fui::makeRect(safe.x, top, safe.width, bottom - top), page);
  return true;
}
