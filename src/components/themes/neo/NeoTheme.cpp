#include "NeoTheme.h"

#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "components/icons/systemIcons.h"
#include "fontIds.h"

namespace {
constexpr int HINT_COUNT = 4;

// Room for a label centred over its button: at least the button, more while the
// labels beside it are short.
int hintLabelRoom(const int index, const int (&widths)[HINT_COUNT], const int* centers) {
  constexpr int GAP = 6;
  constexpr int MIN_WIDTH = 90;
  int room = 150;  // half of it reaches almost to the screen edge
  if (index > 0) room = std::min(room, 2 * (centers[index] - centers[index - 1] - GAP) - widths[index - 1]);
  if (index + 1 < HINT_COUNT) {
    room = std::min(room, 2 * (centers[index + 1] - centers[index] - GAP) - widths[index + 1]);
  }
  return std::max(room, MIN_WIDTH);
}

constexpr int POPUP_MIN_WIDTH = 168;
constexpr int POPUP_MAX_WIDTH = 416;
constexpr int POPUP_ICON_GAP = 12;
constexpr int POPUP_PROGRESS_HEIGHT = 26;  // added below the text

const freeink::Icon* popupBitmap(const PopupIcon icon) {
  switch (icon) {
    case PopupIcon::Moon:
      return &icon_system_moon_28;
    case PopupIcon::Done:
      return &icon_system_done_28;
    case PopupIcon::None:
      break;
  }
  return nullptr;
}

std::vector<std::string> popupLines(const GfxRenderer& renderer, const char* message, const int iconWidth) {
  constexpr int MAX_LINES = 3;
  const int room = std::min(POPUP_MAX_WIDTH, renderer.getScreenWidth() - 2 * NeoMetrics::values.popupMarginX) -
                   2 * NeoMetrics::values.popupMarginX - iconWidth;
  return renderer.wrappedText(UI_10_FONT_ID, message, room, MAX_LINES, EpdFontFamily::BOLD);
}

int widestLine(const GfxRenderer& renderer, const std::vector<std::string>& lines) {
  int width = 0;
  for (const auto& line : lines) {
    width = std::max(width, renderer.getTextWidth(UI_10_FONT_ID, line.c_str(), EpdFontFamily::BOLD));
  }
  return width;
}

int popupIconWidth(const freeink::Icon* icon) { return icon ? icon->w + POPUP_ICON_GAP : 0; }

Rect popupBox(const GfxRenderer& renderer, const std::vector<std::string>& lines, const freeink::Icon* icon) {
  const auto& metrics = NeoMetrics::values;
  const int width =
      std::max(POPUP_MIN_WIDTH, widestLine(renderer, lines) + popupIconWidth(icon) + metrics.popupMarginX * 2);
  const int textHeight = static_cast<int>(lines.size()) * renderer.getLineHeight(UI_10_FONT_ID);
  return Rect{(renderer.getScreenWidth() - width) / 2,
              static_cast<int>(renderer.getScreenHeight() * metrics.popupTopOffsetRatio), width,
              std::max(textHeight, icon ? static_cast<int>(icon->h) : 0) + metrics.popupMarginY * 2};
}

void fillPopupBox(const GfxRenderer& renderer, const Rect& box) {
  const auto& metrics = NeoMetrics::values;
  const int edge = metrics.popupFrameThickness;
  renderer.fillRoundedRect(box.x - edge, box.y - edge, box.width + edge * 2, box.height + edge * 2,
                           metrics.popupCornerRadius + edge, Color::White);
  renderer.fillRoundedRect(box.x, box.y, box.width, box.height, metrics.popupCornerRadius, Color::Black);
}
}  // namespace

// Plain labels over the front buttons, each with an outlined pill at the very
// edge of the screen: a 2 px top, 1 px sides and no bottom. Nothing is drawn
// where a button has no function.
void NeoTheme::drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                               const char* btn4) const {
  if (buttonHintsHidden()) return;

  const char* labels[HINT_COUNT] = {btn1, btn2, btn3, btn4};
  const auto isEmpty = [](const char* label) { return label == nullptr || label[0] == '\0'; };
  if (std::all_of(std::begin(labels), std::end(labels), isEmpty)) return;

  const GfxRenderer::Orientation originalOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  constexpr int HEIGHT = NeoMetrics::values.buttonHintsHeight;
  constexpr int LABEL_HEIGHT = 30;
  constexpr int PILL_WIDTH = 80;
  constexpr int PILL_HEIGHT = 8;
  constexpr int PILL_RADIUS = 6;
  // The centres of the physical buttons: the 528-wide X3 spaces its keys wider
  // than the 480-wide boards.
  constexpr int NARROW_CENTERS[] = {86, 182, 298, 394};
  constexpr int WIDE_CENTERS[] = {103, 199, 329, 425};
  const int width = renderer.getScreenWidth();
  const int* centers = width >= 528 ? WIDE_CENTERS : NARROW_CENTERS;
  const int y = renderer.getScreenHeight() - HEIGHT;
  const int pillY = y + HEIGHT - PILL_HEIGHT;
  const bool grayscale = renderer.getRenderMode() != GfxRenderer::BW && !renderer.grayPlanesAreAbsolute();

  // Without boxes the labels need a clear strip to read over a page or picture.
  // Zero gray-plane bits leave the monochrome hints from the base pass intact.
  renderer.fillRect(0, y, width, HEIGHT, grayscale);
  const int ascent = renderer.getTextHeight(SMALL_FONT_ID);
  const auto drawLine = [&](const char* text, const int center, const int top) {
    renderer.drawText(SMALL_FONT_ID, center - renderer.getTextWidth(SMALL_FONT_ID, text) / 2, top, text);
  };
  int widths[HINT_COUNT]{};
  for (int i = 0; i < HINT_COUNT; i++) {
    if (!isEmpty(labels[i])) widths[i] = renderer.getTextWidth(SMALL_FONT_ID, labels[i]);
  }
  for (int i = 0; i < HINT_COUNT && !grayscale; i++) {
    if (isEmpty(labels[i])) continue;
    const int room = hintLabelRoom(i, widths, centers);
    if (widths[i] <= room) {
      drawLine(labels[i], centers[i], y + (LABEL_HEIGHT - ascent) / 2);
    } else {
      // Two lines set tight, so the second ends above the pill.
      constexpr int LINE_STEP = 15;
      constexpr int LAST_BASELINE = 28;
      const auto lines = renderer.wrappedText(SMALL_FONT_ID, labels[i], room, 2);
      int top = y + LAST_BASELINE - ascent - LINE_STEP * (static_cast<int>(lines.size()) - 1);
      for (const auto& line : lines) {
        drawLine(line.c_str(), centers[i], top);
        top += LINE_STEP;
      }
    }
    const int x = centers[i] - PILL_WIDTH / 2;
    renderer.fillRoundedRect(x, pillY, PILL_WIDTH, PILL_HEIGHT, PILL_RADIUS, true, true, false, false, Color::Black);
    renderer.fillRoundedRect(x + 1, pillY + 2, PILL_WIDTH - 2, PILL_HEIGHT - 2, PILL_RADIUS - 1, true, true, false,
                             false, Color::White);
  }

  renderer.setOrientation(originalOrientation);
}

// Solid ink with a paper edge, so it reads on a page, a list or a picture.
Rect NeoTheme::popupRect(const GfxRenderer& renderer, const char* message, const PopupIcon icon) const {
  const freeink::Icon* const bitmap = popupBitmap(icon);
  return popupBox(renderer, popupLines(renderer, message, popupIconWidth(bitmap)), bitmap);
}

Rect NeoTheme::drawPopup(const GfxRenderer& renderer, const char* message, const PopupIcon icon) const {
  namespace fui = freeink::ui;
  const freeink::Icon* const bitmap = popupBitmap(icon);
  const int iconWidth = popupIconWidth(bitmap);
  const auto lines = popupLines(renderer, message, iconWidth);
  const Rect box = popupBox(renderer, lines, bitmap);
  fillPopupBox(renderer, box);

  const int textWidth = widestLine(renderer, lines);
  const int contentX = box.x + (box.width - iconWidth - textWidth) / 2;
  if (bitmap) {
    fui::GfxRendererTarget target(renderer);
    target.bitmap(fui::makeRect(contentX, box.y + (box.height - bitmap->h) / 2, bitmap->w, bitmap->h),
                  fui::bitmapFromIcon(*bitmap), fui::BitmapMode::Center, fui::Paint::solid(fui::Color::White));
  }
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  int y = box.y + (box.height - static_cast<int>(lines.size()) * lineHeight) / 2;
  for (const auto& line : lines) {
    const int width = renderer.getTextWidth(UI_10_FONT_ID, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, contentX + iconWidth + (textWidth - width) / 2, y, line.c_str(), false,
                      EpdFontFamily::BOLD);
    y += lineHeight;
  }
  renderer.displayBuffer();
  return box;
}

// The popup grows downwards for the bar: its lower part is drawn again each time.
void NeoTheme::fillPopupProgress(const GfxRenderer& renderer, const Rect& layout, const int progress) const {
  constexpr int BAR_HEIGHT = 12;
  constexpr int BAR_BORDER = 2;
  const auto& metrics = NeoMetrics::values;
  const int edge = metrics.popupFrameThickness;
  const int textBottom = layout.y + layout.height - metrics.popupMarginY;
  const int bottom = layout.y + layout.height + POPUP_PROGRESS_HEIGHT;
  const auto fillLower = [&](const int outset, const Color color) {
    renderer.fillRoundedRect(layout.x - outset, textBottom, layout.width + outset * 2, bottom + outset - textBottom,
                             metrics.popupCornerRadius + outset, false, false, true, true, color);
  };
  fillLower(edge, Color::White);
  fillLower(0, Color::Black);

  const int barX = layout.x + metrics.popupMarginX;
  const int barY = bottom - metrics.popupMarginY - BAR_HEIGHT;
  const int barWidth = layout.width - metrics.popupMarginX * 2;
  renderer.fillRoundedRect(barX, barY, barWidth, BAR_HEIGHT, BAR_HEIGHT / 2, Color::White);
  const int inner = barWidth - 2 * BAR_BORDER;
  const int left = inner - inner * std::clamp(progress, 0, 100) / 100;
  if (left > 0) {
    constexpr int INNER_HEIGHT = BAR_HEIGHT - 2 * BAR_BORDER;
    renderer.fillRoundedRect(barX + BAR_BORDER + inner - left, barY + BAR_BORDER, left, INNER_HEIGHT, INNER_HEIGHT / 2,
                             progress <= 0, true, progress <= 0, true, Color::Black);
  }
  renderer.displayWindow(layout.x - edge, textBottom, layout.width + 2 * edge, bottom + edge - textBottom);
}
