#include "ReaderContentsListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "components/DottedTrack.h"
#include "components/ScrollBarMath.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/readerSheetIcons.h"
#include "util/FocusHighlight.h"

namespace fui = freeink::ui;

namespace {
constexpr int TAB_COUNT = 4;
constexpr int TAB_BAR_HEIGHT = 89;
constexpr int TAB_BAR_HEIGHT_WIDE = 58;  // icon beside the label on a short, wide screen
constexpr int TAB_LABEL_HEIGHT = 22;

constexpr int CARD_SIDE = 18;
constexpr int CARD_GAP = 8;
constexpr int CARD_PADDING_X = 16;
constexpr int CARD_PADDING_Y = 12;
constexpr int CARD_TITLE_HEIGHT = 28;
constexpr int CARD_TEXT_GAP = 4;
constexpr uint8_t CARD_RADIUS = 12;

fui::TextStyle textStyle(const fui::FontId font, const fui::Paint ink,
                         const fui::TextAlign align = fui::TextAlign::Left) {
  fui::TextStyle style;
  style.font = font;
  style.align = align;
  return fui::textStyleWithForeground(style, ink);
}

void drawIcon(fui::DrawTarget& target, const freeink::Icon& icon, const int x, const int centerY,
              const fui::Paint ink) {
  target.bitmap(fui::makeRect(x, centerY - icon.h / 2, icon.w, icon.h), fui::bitmapFromIcon(icon),
                fui::BitmapMode::Center, ink);
}
}  // namespace

ReaderContentsListActivity::ReaderContentsListActivity(const char* name, GfxRenderer& renderer,
                                                       MappedInputManager& mappedInput, const ReaderContentsTab tab,
                                                       std::string bookTitle, const bool wantsTouchLongPress)
    : UiListActivity(name, renderer, mappedInput, wantsTouchLongPress), tab(tab), bookTitle(std::move(bookTitle)) {}

bool ReaderContentsListActivity::tabbed() { return UITheme::getInstance().getMetrics().readerSheets; }

void ReaderContentsListActivity::onEnter() {
  UiListActivity::onEnter();
  if (tabbed()) app.on(ACTION_CONTENTS_TAB, &ReaderContentsListActivity::tabTrampoline, this);
}

void ReaderContentsListActivity::tabTrampoline(const fui::ActionEvent& event, void* user) {
  static_cast<ReaderContentsListActivity*>(user)->openTab(event.value);
}

void ReaderContentsListActivity::openTab(const int index) {
  app.clearTapFlash();
  if (index < 0 || index >= TAB_COUNT || index == static_cast<int>(tab)) return;
  setResult(ContentsTabResult{static_cast<ReaderContentsTab>(index)});
  finish();
}

bool ReaderContentsListActivity::handleTabButtons() {
  using Button = MappedInputManager::Button;
  if (!tabbed()) return false;
  if (mappedInput.wasReleased(Button::Left)) {
    openTab((static_cast<int>(tab) + TAB_COUNT - 1) % TAB_COUNT);
    return true;
  }
  if (mappedInput.wasReleased(Button::Right)) {
    openTab((static_cast<int>(tab) + 1) % TAB_COUNT);
    return true;
  }
  // Their press and hold would move the selection as well.
  return mappedInput.isPressed(Button::Left) || mappedInput.isPressed(Button::Right);
}

void ReaderContentsListActivity::buildTabs(UiScreen& screen) {
  if (!tabbed()) return;
  struct Item {
    StrId label;
    const freeink::Icon& icon;
  };
  // Indexed by ReaderContentsTab.
  static constexpr Item ITEMS[TAB_COUNT] = {
      {StrId::STR_TOOL_CONTENTS, icon_sheet_contents_28},
      {StrId::STR_BOOKMARKS, icon_sheet_bookmark_28},
      {StrId::STR_CLIPPINGS, icon_sheet_clipping_28},
      {StrId::STR_TOOL_FOOTNOTES, icon_sheet_footnote_28},
  };
  const fui::Paint black = fui::Paint::solid(fui::Color::Black);
  auto& target = screen.target();
  const bool wide = renderer.getScreenWidth() > renderer.getScreenHeight();
  const fui::Rect bar = screen.takeBottom(static_cast<int16_t>(wide ? TAB_BAR_HEIGHT_WIDE : TAB_BAR_HEIGHT));
  target.fill(fui::makeRect(bar.x, bar.y, bar.width, 2), black);
  const int width = bar.width / TAB_COUNT;
  for (int i = 0; i < TAB_COUNT; ++i) {
    const fui::Rect slot = fui::makeRect(bar.x + i * width, bar.y + 2, width, bar.height - 2);
    const bool active = i == static_cast<int>(tab);
    const fui::Paint ink = active ? fui::Paint::solid(fui::Color::White) : black;
    if (active) target.fill(slot.inset(fui::Insets{6, 6, 6, 6}), black, CARD_RADIUS);
    const freeink::Icon& icon = ITEMS[i].icon;
    const char* label = I18N.get(ITEMS[i].label);
    auto style = textStyle(FONT_LIST_DETAIL, ink, fui::TextAlign::Center);
    if (wide) {
      constexpr int GAP = 8;
      const int text = std::min<int>(target.measureText(style.font, label, style).width, width - icon.w - GAP - 16);
      const int x = slot.x + (width - icon.w - GAP - text) / 2;
      drawIcon(target, icon, x, slot.y + slot.height / 2, ink);
      target.text(fui::makeRect(x + icon.w + GAP, slot.y, text, slot.height), label, style);
    } else {
      constexpr int GAP = 4;
      const int top = slot.y + (slot.height - icon.h - GAP - TAB_LABEL_HEIGHT) / 2;
      drawIcon(target, icon, slot.x + (width - icon.w) / 2, top + icon.h / 2, ink);
      // Off the filled tab a long name may use the empty edge of the tabs beside it.
      const int edge = active ? 6 : -4;
      target.text(fui::makeRect(slot.x + edge, top + icon.h + GAP, width - 2 * edge, TAB_LABEL_HEIGHT), label, style);
    }
    screen.frame().hit(slot, ACTION_CONTENTS_TAB, static_cast<int16_t>(i), fui::InputTouch);
  }
}

void ReaderContentsListActivity::buildCards(UiScreen& screen, const int textLines) {
  auto& target = screen.target();
  const int count = listCount();
  const int textHeight = textLines > 0 ? CARD_TEXT_GAP + textLines * target.lineHeight(FONT_LIST_DETAIL) : 0;
  const int height = 2 * CARD_PADDING_Y + CARD_TITLE_HEIGHT + textHeight;
  const fui::Rect area = screen.body();
  const int slots = std::max(1, (area.height + CARD_GAP) / (height + CARD_GAP));

  // ListNav keeps the selection and applies swipes; one unit is one card here.
  auto& cards = activeNav();
  fui::ListProps props = makeListProps();
  cards.syncToProps(fui::makeRect(0, 0, 1, 2 * slots), 1, 1, count, props, 0);
  const int selected = props.selectedIndex;
  const int top = std::clamp(cards.top, 0, std::max(0, count - slots));
  cards.drawnCount = count;
  cards.onListRendered(static_cast<uint16_t>(top), slots, true);

  for (int i = top; i < std::min(count, top + slots); ++i) {
    const fui::Rect rect =
        fui::makeRect(area.x + CARD_SIDE, area.y + (i - top) * (height + CARD_GAP), area.width - 2 * CARD_SIDE, height);
    Card card;
    describeCard(i, card);
    drawCard(target, rect, card, focus_highlight::visible() && i == selected);
    screen.frame().hit(rect, ACTION_ROW, static_cast<int16_t>(i), fui::InputTouch | fui::InputLongPress);
  }
  drawScrollBar(screen, area, top, slots, count);
}

void ReaderContentsListActivity::drawScrollBar(UiScreen& screen, const fui::Rect area, const int first,
                                               const int visible, const int count) {
  // Midway between the screen edge and the selected row's fill.
  constexpr int RIGHT = 8;
  const int height = area.height - CARD_GAP;  // clear of the line above the tabs
  const ScrollSegment segment = scrollSegment(first, visible, count, height);
  if (segment.length == 0) return;
  drawScrollTrack(screen.target(), area.right() - RIGHT, area.y, height, segment.offset, segment.length);
}

void ReaderContentsListActivity::drawCard(fui::DrawTarget& target, const fui::Rect rect, const Card& card,
                                          const bool focused) const {
  const fui::Paint black = fui::Paint::solid(fui::Color::Black);
  const fui::Paint ink = focused ? fui::Paint::solid(fui::Color::White) : black;
  const fui::Paint paper = focused ? black : fui::Paint::solid(fui::Color::White);
  if (focused) {
    target.fill(rect, black, CARD_RADIUS);
  } else {
    target.stroke(rect, black, 2, CARD_RADIUS);
  }
  const fui::Rect inner = rect.inset(fui::Insets{CARD_PADDING_Y, CARD_PADDING_X, CARD_PADDING_Y, CARD_PADDING_X});
  constexpr int GAP = 10;
  int left = inner.x;
  int right = inner.right();
  const int center = inner.y + CARD_TITLE_HEIGHT / 2;
  if (card.number) {
    constexpr int CIRCLE = 28;
    const fui::Rect circle = fui::makeRect(left, center - CIRCLE / 2, CIRCLE, CIRCLE);
    target.fill(circle, ink, CIRCLE / 2);
    target.text(circle, card.number, textStyle(fui::GfxRendererTarget::FONT_LABEL, paper, fui::TextAlign::Center));
    left += CIRCLE + GAP;
  } else if (card.icon) {
    drawIcon(target, *card.icon, left, center, ink);
    left += card.icon->w + GAP;
  }
  if (card.meta) {
    const auto style = textStyle(fui::GfxRendererTarget::FONT_LABEL, ink, fui::TextAlign::Right);
    const int width = target.measureText(style.font, card.meta, style).width;
    target.text(fui::makeRect(right - width, inner.y, width, CARD_TITLE_HEIGHT), card.meta, style);
    right -= width + GAP;
  }
  target.text(fui::makeRect(left, inner.y, right - left, CARD_TITLE_HEIGHT), card.title,
              textStyle(FONT_LIST_LABEL, ink));
  if (!card.text) return;
  fui::Rect text = inner;
  text.y = fui::clampI16(inner.y + CARD_TITLE_HEIGHT + CARD_TEXT_GAP);
  text.height = fui::clampI16(inner.bottom() - text.y);
  if (card.quote) {
    constexpr int BAR = 4;
    target.fill(fui::makeRect(text.x, text.y, BAR, text.height), ink);
    text.x = fui::clampI16(text.x + BAR + GAP);
    text.width = fui::clampI16(text.width - BAR - GAP);
  }
  auto style = textStyle(FONT_LIST_DETAIL, ink);
  style.maxLines = static_cast<uint8_t>(std::max(1, text.height / target.lineHeight(FONT_LIST_DETAIL)));
  target.text(text, card.text, style);
}

void ReaderContentsListActivity::drawEmpty(UiScreen& screen, const freeink::Icon& icon, const char* message,
                                           const char* detail) const {
  auto& target = screen.target();
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const fui::Rect body = screen.body();
  constexpr int LINE = 32;
  constexpr int GAP = 14;
  int y = body.y + (body.height - icon.h - GAP - LINE - (detail ? LINE : 0)) / 2;
  drawIcon(target, icon, body.x + (body.width - icon.w) / 2, y + icon.h / 2, ink);
  y += icon.h + GAP;
  const fui::Rect line = fui::makeRect(body.x + CARD_SIDE, y, body.width - 2 * CARD_SIDE, LINE);
  target.text(line, message, textStyle(fui::GfxRendererTarget::FONT_BODY, ink, fui::TextAlign::Center));
  if (!detail) return;
  target.text(fui::makeRect(line.x, line.bottom(), line.width, LINE), detail,
              textStyle(FONT_LIST_DETAIL, ink, fui::TextAlign::Center));
}

void ReaderContentsListActivity::drawFooter() {
  if (!tabbed()) {
    UiListActivity::drawFooter();
    return;
  }
  const auto labels =
      mappedInput.mapLabels(tr(STR_BACK), listCount() > 0 ? tr(STR_SELECT) : "", tr(STR_DIR_LEFT), tr(STR_DIR_RIGHT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}
