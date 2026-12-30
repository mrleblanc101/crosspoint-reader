#include "TransferUi.h"

#include <FreeInkUIIcon.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "components/MessagePage.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/systemIcons.h"
#include "util/QrUtils.h"

namespace fui = freeink::ui;

namespace {
constexpr int SIDE = 24;
constexpr int LINE_HEIGHT = 52;
constexpr int STEP_CIRCLE = 28;
constexpr int STEP_GAP = 12;

const fui::Paint INK = fui::Paint::solid(fui::Color::Black);

fui::TextStyle textStyle(const fui::FontId font, const fui::TextAlign align = fui::TextAlign::Left,
                         const bool bold = false, const uint8_t maxLines = 1) {
  fui::TextStyle style;
  style.font = font;
  style.align = align;
  style.bold = bold;
  style.maxLines = maxLines;
  return style;
}

// The screen between the header and the button hints.
fui::Rect contentArea(const GfxRenderer& renderer) {
  auto& theme = UITheme::getInstance();
  const Rect safe = theme.getScreenSafeArea(renderer, true, false);
  const Rect header = theme.getHeaderRect(renderer, true, false);
  const int top = std::max(safe.y, header.y + header.height);
  return fui::makeRect(safe.x, top, safe.width, safe.y + safe.height - top);
}

// A one-pixel dither is a dotted line.
void drawRule(fui::DrawTarget& target, const int x, const int y, const int width) {
  target.fill(fui::makeRect(x, y, width, 1), fui::Paint::dither(fui::Color::DarkGray));
}

// Draws wrapped text and returns the y below it.
int drawText(fui::DrawTarget& target, const int x, const int y, const int width, const char* text,
             const fui::TextStyle& style) {
  const int height = fui::measureWrappedText(target, text, style, fui::clampI16(width)).height;
  target.text(fui::makeRect(x, y, width, height), text, style);
  return y + height;
}

// A numbered step and its text; returns the y below both.
int drawStep(fui::DrawTarget& target, const int x, const int y, const int width, const char number, const char* text,
             const fui::TextStyle& style) {
  const char label[] = {number, '\0'};
  const fui::Rect circle = fui::makeRect(x, y, STEP_CIRCLE, STEP_CIRCLE);
  target.stroke(circle, INK, 2, STEP_CIRCLE / 2);
  target.text(circle, label, textStyle(fui::GfxRendererTarget::FONT_LABEL, fui::TextAlign::Center));
  const int textX = x + STEP_CIRCLE + STEP_GAP;
  const int textWidth = width - STEP_CIRCLE - STEP_GAP;
  const int height = fui::measureWrappedText(target, text, style, fui::clampI16(textWidth)).height;
  // One line sits beside the number's middle, more start at its top.
  const int offset = std::max(0, (STEP_CIRCLE - height) / 2);
  return std::max(y + STEP_CIRCLE, drawText(target, textX, y + offset, textWidth, text, style));
}

// The instructions carry their own number and quotes for themes that print them as they are.
std::string instructionText(const char* text) {
  // One ASCII digit, or an Arabic or Persian one (U+0660, U+06F0), of two bytes.
  const auto byte = [text](const int i) { return static_cast<uint8_t>(text[i]); };
  int digit = 0;
  if (byte(0) >= '0' && byte(0) <= '9') {
    digit = 1;
  } else if ((byte(0) == 0xD9 && byte(1) >= 0xA0 && byte(1) <= 0xA9) ||
             (byte(0) == 0xDB && byte(1) >= 0xB0 && byte(1) <= 0xB9)) {
    digit = 2;
  }
  if (digit > 0 && text[digit] == ')') {
    text += digit + 1;
    while (*text == ' ') ++text;
  }
  std::string result = text;
  if (result.size() > 2 && result.front() == '"' && result.back() == '"' && result.find('"', 1) == result.size() - 1) {
    result = result.substr(1, result.size() - 2);
  }
  return result;
}
}  // namespace

namespace transfer_ui {
int signalBars(const int rssi, const int currentBars) {
  static constexpr int RISE_DBM[] = {-85, -75, -65, -55};
  static constexpr int FALL_DBM[] = {-88, -78, -68, -58};
  int bars = std::clamp(currentBars, 0, 4);
  while (bars < 4 && rssi >= RISE_DBM[bars]) bars++;
  while (bars > 0 && rssi < FALL_DBM[bars - 1]) bars--;
  return bars;
}

int signalLevel(const int rssi) { return std::max(1, signalBars(rssi, 0)); }

void drawNetworkLine(const GfxRenderer& renderer, const int level, const char* network, const char* note) {
  static const freeink::Icon* const SIGNALS[] = {&icon_system_wifi_off_28, &icon_system_wifi_0_28,
                                                 &icon_system_wifi_1_28, &icon_system_wifi_2_28,
                                                 &icon_system_wifi_3_28};
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const fui::Rect area = contentArea(renderer);
  const freeink::Icon& icon = *SIGNALS[std::clamp(level, 0, 4)];
  constexpr int GAP = 12;
  const int right = area.right() - SIDE;
  int x = area.x + SIDE;
  target.bitmap(fui::makeRect(x, area.y + (LINE_HEIGHT - icon.h) / 2, icon.w, icon.h), fui::bitmapFromIcon(icon),
                fui::BitmapMode::Center);
  x += icon.w + GAP;
  const auto noteStyle = textStyle(FONT_LIST_DETAIL, fui::TextAlign::Right);
  const int noteWidth = target.measureText(noteStyle.font, note, noteStyle).width;
  target.text(fui::makeRect(right - noteWidth, area.y, noteWidth, LINE_HEIGHT), note, noteStyle);
  target.text(fui::makeRect(x, area.y, right - noteWidth - GAP - x, LINE_HEIGHT), network,
              textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, true));
  drawRule(target, area.x + SIDE, area.y + LINE_HEIGHT, area.width - 2 * SIDE);
}

void drawWebAddress(const GfxRenderer& renderer, const std::string& url, const std::string& alternativeUrl) {
  constexpr int QR_SIZE = 264;
  constexpr int URL_GAP = 12;
  constexpr int ALTERNATIVE_GAP = 4;
  constexpr int QR_TOP = 32;
  constexpr int QR_BOTTOM = 20;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  fui::Rect area = contentArea(renderer);
  area.y += LINE_HEIGHT;
  area.height -= LINE_HEIGHT;
  const int x = area.x + SIDE;
  const int width = area.width - 2 * SIDE;
  const auto text = textStyle(FONT_LIST_LABEL, fui::TextAlign::Center, true, 2);
  const auto address = textStyle(fui::GfxRendererTarget::FONT_BODY, fui::TextAlign::Center, true);
  const auto alternative = textStyle(monoFontFor(alternativeUrl.c_str()), fui::TextAlign::Center);
  const auto hint = textStyle(FONT_LIST_LABEL, fui::TextAlign::Center, false, 2);
  const std::string scan = message_page::withoutTrailingColon(tr(STR_SCAN_QR_HINT));

  const auto heightOf = [&](const char* value, const fui::TextStyle& style) {
    return fui::measureWrappedText(target, value, style, fui::clampI16(width)).height;
  };
  const int height = heightOf(tr(STR_OPEN_URL_HINT), text) + URL_GAP + heightOf(url.c_str(), address) +
                     ALTERNATIVE_GAP + heightOf(alternativeUrl.c_str(), alternative) + QR_TOP + QR_SIZE + QR_BOTTOM +
                     heightOf(scan.c_str(), hint);
  int y = area.y + std::max(URL_GAP, (area.height - height) / 2);
  y = drawText(target, x, y, width, tr(STR_OPEN_URL_HINT), text) + URL_GAP;
  y = drawText(target, x, y, width, url.c_str(), address) + ALTERNATIVE_GAP;
  y = drawText(target, x, y, width, alternativeUrl.c_str(), alternative) + QR_TOP;
  QrUtils::drawQrCode(renderer, Rect{area.x + (area.width - QR_SIZE) / 2, y, QR_SIZE, QR_SIZE}, url);
  y += QR_SIZE + QR_BOTTOM;
  drawText(target, x, y, width, scan.c_str(), hint);
}

void drawHotspot(const GfxRenderer& renderer, const std::string& network, const std::string& joinCode,
                 const std::string& url, const std::string& alternativeUrl) {
  constexpr int QR_SIZE = 198;
  constexpr int QR_GAP = 18;
  constexpr int SECTION_TOP = 22;
  constexpr int TEXT_GAP = 6;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const fui::Rect area = contentArea(renderer);
  const int x = area.x + SIDE;
  const int width = area.width - 2 * SIDE;
  const auto stepStyle = textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, true, 2);
  const int textX = x + QR_SIZE + QR_GAP;
  const int textWidth = width - QR_SIZE - QR_GAP;

  const auto drawFacts = [&](const int top, const char* first, const fui::TextStyle& firstStyle, const char* second,
                             const fui::TextStyle& secondStyle) {
    const int firstHeight = fui::measureWrappedText(target, first, firstStyle, fui::clampI16(textWidth)).height;
    const int secondHeight = fui::measureWrappedText(target, second, secondStyle, fui::clampI16(textWidth)).height;
    int y = top + (QR_SIZE - firstHeight - TEXT_GAP - secondHeight) / 2;
    y = drawText(target, textX, y, textWidth, first, firstStyle) + TEXT_GAP;
    drawText(target, textX, y, textWidth, second, secondStyle);
  };

  int y = drawStep(target, x, area.y + SECTION_TOP, width, '1', tr(STR_CONNECT_WIFI_HINT), stepStyle) + QR_GAP;
  QrUtils::drawQrCode(renderer, Rect{x, y, QR_SIZE, QR_SIZE}, joinCode);
  drawFacts(y, network.c_str(), textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, true, 3), tr(STR_NO_PASSWORD),
            textStyle(FONT_LIST_DETAIL, fui::TextAlign::Left, false, 2));
  y += QR_SIZE + SECTION_TOP;
  drawRule(target, x, y, width);

  y = drawStep(target, x, y + SECTION_TOP, width, '2', tr(STR_OPEN_URL_HINT), stepStyle) + QR_GAP;
  QrUtils::drawQrCode(renderer, Rect{x, y, QR_SIZE, QR_SIZE}, url);
  const auto urlStyle = textStyle(fui::GfxRendererTarget::FONT_LABEL, fui::TextAlign::Left, false, 3);
  // An address too wide for the column breaks after its scheme, not inside the host name.
  const size_t scheme = url.find("//");
  std::string shown = url;
  if (scheme != std::string::npos && target.measureText(urlStyle.font, url.c_str(), urlStyle).width > textWidth) {
    shown.insert(scheme + 2, 1, '\n');
  }
  drawFacts(y, shown.c_str(), urlStyle, alternativeUrl.c_str(),
            textStyle(monoFontFor(alternativeUrl.c_str()), fui::TextAlign::Left, false, 3));
}

int calibreStatusTop(const GfxRenderer& renderer) {
  // Below the setup steps, and never so low that the progress bar does not fit.
  constexpr int DESIGN_TOP = 380;
  constexpr int STATUS_HEIGHT = 210;
  const fui::Rect area = contentArea(renderer);
  return std::min(area.y + DESIGN_TOP, area.bottom() - STATUS_HEIGHT);
}

void drawSteps(const GfxRenderer& renderer, const StrId* const steps, const size_t count) {
  constexpr int TOP = 24;
  constexpr int GAP = 20;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const fui::Rect area = contentArea(renderer);
  const auto style = textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, false, 6);
  int y = area.y + TOP;
  for (size_t i = 0; i < count; ++i) {
    y = drawStep(target, area.x + SIDE, y, area.width - 2 * SIDE, static_cast<char>('1' + i), I18N.get(steps[i]),
                 style) +
        GAP;
  }
}

void drawCalibreSetup(const GfxRenderer& renderer) {
  constexpr int SECTION_TOP = 24;
  constexpr int HEADING_GAP = 16;
  constexpr int ROW_GAP = 10;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const fui::Rect area = contentArea(renderer);
  const int x = area.x + SIDE;
  const int width = area.width - 2 * SIDE;
  int y = area.y + LINE_HEIGHT + SECTION_TOP;
  y = drawText(target, x, y, width, tr(STR_CALIBRE_SETUP),
               textStyle(fui::GfxRendererTarget::FONT_BODY, fui::TextAlign::Left, true)) +
      HEADING_GAP;
  const auto style = textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, false, 2);
  constexpr StrId STEPS[] = {StrId::STR_CALIBRE_INSTRUCTION_1, StrId::STR_CALIBRE_INSTRUCTION_2,
                             StrId::STR_CALIBRE_INSTRUCTION_3};
  for (size_t i = 0; i < std::size(STEPS); ++i) {
    y = drawStep(target, x, y, width, static_cast<char>('1' + i), instructionText(I18N.get(STEPS[i])).c_str(), style) +
        ROW_GAP;
  }
  drawText(target, x, y + ROW_GAP, width, instructionText(tr(STR_CALIBRE_INSTRUCTION_4)).c_str(),
           textStyle(FONT_LIST_DETAIL, fui::TextAlign::Left, false, 2));
}

void drawCalibreStatus(const GfxRenderer& renderer, const CalibreStatus& status) {
  constexpr int SECTION_TOP = 24;
  constexpr int TEXT_GAP = 10;
  constexpr int BAR_TOP = 20;
  constexpr int BAR_HEIGHT = 24;
  fui::GfxRendererTarget target = makeUiTarget(renderer);
  const fui::Rect area = contentArea(renderer);
  const int x = area.x + SIDE;
  const int width = area.width - 2 * SIDE;
  const int top = calibreStatusTop(renderer);
  renderer.fillRect(0, top, renderer.getScreenWidth(), renderer.getScreenHeight() - top, false);
  drawRule(target, x, top, width);

  int y = drawText(target, x, top + SECTION_TOP, width, status.heading,
                   textStyle(fui::GfxRendererTarget::FONT_BODY, fui::TextAlign::Left, true)) +
          TEXT_GAP;
  y = drawText(target, x, y, width, status.text, textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, false, 2));
  if (status.total == 0) return;

  y += BAR_TOP;
  const size_t received = std::min(status.received, status.total);
  const int percent = static_cast<int>(static_cast<uint64_t>(received) * 100 / status.total);
  const fui::Rect bar = fui::makeRect(x, y, width, BAR_HEIGHT);
  target.stroke(bar, INK, 2, BAR_HEIGHT / 2);
  if (percent > 0) {
    target.fill(fui::makeRect(x, y, std::max(BAR_HEIGHT, width * percent / 100), BAR_HEIGHT), INK, BAR_HEIGHT / 2);
  }
  y += BAR_HEIGHT + TEXT_GAP;
  constexpr float MEGABYTE = 1024.0f * 1024.0f;
  char text[32];
  const auto numbers = textStyle(fui::GfxRendererTarget::FONT_LABEL);
  const int lineHeight = target.lineHeight(numbers.font);
  snprintf(text, sizeof(text), "%d%%", percent);
  target.text(fui::makeRect(x, y, width, lineHeight), text, numbers);
  snprintf(text, sizeof(text), "%.1f / %.1f MB", received / MEGABYTE, status.total / MEGABYTE);
  target.text(fui::makeRect(x, y, width, lineHeight), text,
              textStyle(fui::GfxRendererTarget::FONT_LABEL, fui::TextAlign::Right));
}
}  // namespace transfer_ui
