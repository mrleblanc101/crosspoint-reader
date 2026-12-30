#include "MessagePage.h"

#include <BoardConfig.h>
#include <FreeInkUIIcon.h>
#include <I18n.h>

#include <algorithm>
#include <string_view>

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
    case MessageIcon::Wifi:
      return &icon_message_wifi_64;
    case MessageIcon::WifiOff:
      return &icon_message_wifi_off_64;
    case MessageIcon::Hotspot:
      return &icon_message_hotspot_64;
    case MessageIcon::Library:
      return &icon_message_library_64;
    case MessageIcon::Usb:
      return &icon_message_usb_64;
    case MessageIcon::Image:
      return &icon_message_image_64;
    case MessageIcon::None:
      break;
  }
  return nullptr;
}

// The full-width button, or with `half` the right one of a pair.
fui::Rect actionRect(const GfxRenderer& renderer, const bool half) {
  using namespace message_page;
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int width = safe.width - 2 * SIDE_PADDING;
  const int buttonWidth = half ? (width - BUTTON_GAP) / 2 : width;
  return fui::makeRect(safe.x + SIDE_PADDING + width - buttonWidth, safe.y + safe.height - SIDE_PADDING - BUTTON_HEIGHT,
                       buttonWidth, BUTTON_HEIGHT);
}

bool contains(const fui::Rect rect, const int x, const int y) {
  return x >= rect.x && x < rect.right() && y >= rect.y && y < rect.bottom();
}

fui::Rect secondaryRect(const fui::Rect action) {
  return fui::makeRect(action.x - message_page::BUTTON_GAP - action.width, action.y, action.width, action.height);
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

std::string withoutTrailingColon(const char* text) {
  std::string result = text;
  while (!result.empty() && (result.back() == ':' || result.back() == ' ')) result.pop_back();
  return result;
}

// "« Back" is the text of a key hint; inside a button the arrow says nothing.
// Languages written from the right have it at the end.
std::string withoutHintArrow(const char* label) {
  constexpr std::string_view LEADING = "« ";
  constexpr std::string_view TRAILING = " »";
  std::string_view text = label;
  if (text.starts_with(LEADING)) text.remove_prefix(LEADING.size());
  if (text.ends_with(TRAILING)) text.remove_suffix(TRAILING.size());
  return std::string(text);
}

namespace {
constexpr int BUTTON_PADDING = 12;
}

bool buttonNeedsSmallText(const fui::DrawTarget& target, const fui::Rect rect, const char* label) {
  fui::TextStyle style;
  return target.measureText(fui::GfxRendererTarget::FONT_BODY, label, style).width > rect.width - 2 * BUTTON_PADDING;
}

void drawButton(fui::DrawTarget& target, const fui::Rect rect, const char* label, const bool primary,
                const bool selected, const bool smallText) {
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
  style.font = smallText || buttonNeedsSmallText(target, rect, label) ? fui::GfxRendererTarget::FONT_SMALL
                                                                      : fui::GfxRendererTarget::FONT_BODY;
  const fui::Rect text = rect.inset(fui::Insets{0, BUTTON_PADDING, 0, BUTTON_PADDING});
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
    const fui::Rect action = actionRect(renderer, page.secondary != nullptr);
    bottom = action.y;
    const std::string label = withoutHintArrow(page.action);
    if (page.secondary) {
      const std::string other = withoutHintArrow(page.secondary);
      const fui::Rect rect = secondaryRect(action);
      const bool small =
          buttonNeedsSmallText(target, action, label.c_str()) || buttonNeedsSmallText(target, rect, other.c_str());
      drawButton(target, rect, other.c_str(), false, false, small);
      drawButton(target, action, label.c_str(), true, false, small);
    } else {
      drawButton(target, action, label.c_str(), true, false);
    }
  }
  message_page::drawContent(target, fui::makeRect(safe.x, top, safe.width, bottom - top), page);
  return true;
}

MessageButton messagePageButtonAt(const GfxRenderer& renderer, const int x, const int y) {
  if (!BoardConfig::hasTouch()) return MessageButton::None;
  const fui::Rect action = actionRect(renderer, true);
  if (contains(action, x, y)) return MessageButton::Action;
  return contains(secondaryRect(action), x, y) ? MessageButton::Secondary : MessageButton::None;
}

bool messagePageActionAt(const GfxRenderer& renderer, const int x, const int y) {
  return BoardConfig::hasTouch() && contains(actionRect(renderer, false), x, y);
}

void showLibraryRebuilding(const GfxRenderer& renderer) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  if (!metrics.messagePages) {
    GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
    return;
  }
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 tr(STR_LIBRARY), nullptr, /*backButton=*/false);
  drawMessagePage(renderer, {.icon = MessageIcon::Library, .heading = tr(STR_LIBRARY_REBUILDING)});
  renderer.displayBuffer();
}
