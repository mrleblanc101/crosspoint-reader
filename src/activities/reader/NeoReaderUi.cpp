#include "NeoReaderUi.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "ReaderSlider.h"
#include "components/PageFooter.h"
#include "components/SheetStyle.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/navIcons.h"
#include "components/icons/readerSheetIcons.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId action(const ReaderToolbarUi::Event event) { return static_cast<fui::ActionId>(event); }

constexpr int SIDE = 20;
constexpr uint8_t RADIUS = 10;
constexpr int FOCUS_OUTSET = 4;

// Menu, from the top of the sheet.
constexpr int MENU_HEIGHT = 252;
constexpr int INFO_HEIGHT = 30;
constexpr int SLIDER_TOP = 84;
constexpr int SLIDER_HEIGHT = 48;
constexpr int STEP_GAP = 10;
constexpr int THUMB_WIDTH = 48;
constexpr int TOOLS_TOP = 152;
constexpr int TOOL_BUTTON = 52;
constexpr int TOOL_LABEL_GAP = 6;
constexpr int TOOL_LABEL_HEIGHT = 22;
constexpr int RIBBON_WIDTH = 28;
constexpr int RIBBON_HEIGHT = 32;
constexpr int RIBBON_NOTCH = 10;

// Panels.
constexpr int BAR_HEIGHT = 48;
constexpr int BAR_GAP = 12;
constexpr int BOTTOM_PADDING = 12;
constexpr int PLAIN_ROW_HEIGHT = 58;
constexpr int ICON_ROW_HEIGHT = 56;
constexpr int SECTION_HEIGHT = 36;
constexpr int FOOTER_HEIGHT = 48;

const fui::Paint INK = fui::Paint::solid(fui::Color::Black);
const fui::Paint PAPER = fui::Paint::solid(fui::Color::White);

fui::TextStyle textStyle(const fui::FontId font, const fui::TextAlign align = fui::TextAlign::Left) {
  fui::TextStyle style;
  style.font = font;
  style.align = align;
  return style;
}

void drawIcon(fui::DrawTarget& target, const freeink::Icon& icon, const fui::Rect rect, const fui::Paint ink) {
  target.bitmap(fui::makeRect(rect.x + (rect.width - icon.w) / 2, rect.y + (rect.height - icon.h) / 2, icon.w, icon.h),
                fui::bitmapFromIcon(icon), fui::BitmapMode::Center, ink);
}

void drawFocusRing(fui::DrawTarget& target, const fui::Rect rect) {
  target.stroke(fui::makeRect(rect.x - FOCUS_OUTSET, rect.y - FOCUS_OUTSET, rect.width + 2 * FOCUS_OUTSET,
                              rect.height + 2 * FOCUS_OUTSET),
                INK, 2, RADIUS + FOCUS_OUTSET);
}

// Same switch as the theme's lists.
void drawSwitch(fui::DrawTarget& target, const int right, const int centerY, const bool on, const fui::Paint ink,
                const fui::Paint paper) {
  constexpr int WIDTH = 48;
  constexpr int HEIGHT = 26;
  constexpr int KNOB = 18;
  constexpr int INSET = 4;
  const fui::Rect rect = fui::makeRect(right - WIDTH, centerY - HEIGHT / 2, WIDTH, HEIGHT);
  if (on) {
    target.fill(rect, ink, HEIGHT / 2);
  } else {
    target.stroke(rect, ink, 2, HEIGHT / 2);
  }
  target.fill(fui::makeRect(on ? rect.right() - INSET - KNOB : rect.x + INSET, rect.y + INSET, KNOB, KNOB),
              on ? paper : ink, KNOB / 2);
}
}  // namespace

int NeoReaderUi::sliderPage(const int permille) const {
  return readerSliderPage(permille, trackWidth, THUMB_WIDTH, sheet.pageCount);
}

bool NeoReaderUi::stepPage(const int direction) {
  const int next = std::clamp(page + direction, 0, pages - 1);
  if (next == page) return false;
  page = next;
  return true;
}

fui::Rect NeoReaderUi::openSheet(UiScreen& screen, const int height) {
  auto& target = screen.target();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const fui::Rect rect = fui::makeRect(safe.x, safe.y + safe.height - height, safe.width, height);
  // Taps outside the sheet close it; taps between its controls do nothing.
  screen.frame().hit(screen.frame().screen(), action(Event::Dismiss), 0, fui::InputTouch);
  screen.frame().hit(rect, action(Event::Row), -1, fui::InputTouch);
  drawSheetScrim(renderer, rect.y);
  // The page has no button hints, so its text would show between them.
  const Rect content = UITheme::getContentArea(renderer);
  const int right = content.x + content.width;
  const int bottom = content.y + content.height;
  target.fill(fui::makeRect(content.x, content.y, content.width, safe.y - content.y), PAPER);
  target.fill(fui::makeRect(content.x, content.y, safe.x - content.x, content.height), PAPER);
  target.fill(fui::makeRect(safe.x + safe.width, content.y, right - safe.x - safe.width, content.height), PAPER);
  target.fill(fui::makeRect(content.x, safe.y + safe.height, content.width, bottom - safe.y - safe.height), PAPER);
  target.fill(rect, PAPER);
  drawSheetFrame(target, rect);
  return rect;
}

void NeoReaderUi::build(UiScreen& screen) {
  if (!sheet.panel) {
    buildMenu(screen, openSheet(screen, MENU_HEIGHT));
    return;
  }
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const bool bar = sheet.title || sheet.tabCount > 0;
  const int chrome = SHEET_CONTENT_TOP + (bar ? BAR_HEIGHT + BAR_GAP : 0) + BOTTOM_PADDING;
  int content = 0;
  for (int i = 0; i < sheet.rowCount; ++i) content += fullRowHeight(i);
  // A short, wide screen needs nearly all of its height for a few rows.
  const int percent = safe.width > safe.height ? 90 : sheet.maxHeightPercent;
  const int cap = safe.height * percent / 100;
  const bool paged = chrome + content > cap;
  buildPanel(screen, openSheet(screen, paged ? cap : chrome + content), paged);
}

void NeoReaderUi::buildMenu(UiScreen& screen, const fui::Rect rect) {
  auto& target = screen.target();
  const fui::Rect line = fui::makeRect(rect.x + SIDE, rect.y + SHEET_CONTENT_TOP, rect.width - 2 * SIDE, INFO_HEIGHT);
  char percent[8];
  snprintf(percent, sizeof(percent), "%d%%", sheet.bookPercent);
  char pageText[24];
  snprintf(pageText, sizeof(pageText), "%d/%d", sheet.page + 1, std::max(sheet.pageCount, sheet.page + 1));

  constexpr fui::FontId NUMBERS = fui::GfxRendererTarget::FONT_LABEL;
  constexpr int GAP = 10;
  constexpr int DOT = 4;
  const int percentWidth = target.measureText(NUMBERS, percent, textStyle(NUMBERS)).width;
  const int pageWidth = target.measureText(NUMBERS, pageText, textStyle(NUMBERS)).width;
  target.text(line, percent, textStyle(NUMBERS, fui::TextAlign::Right));

  auto titleStyle = textStyle(fui::GfxRendererTarget::FONT_BODY);
  titleStyle.bold = true;
  const char* title = sheet.chapterTitle ? sheet.chapterTitle : "";
  const int room = line.width - percentWidth - pageWidth - 4 * GAP - DOT;
  const int titleWidth = std::min<int>(room, target.measureText(titleStyle.font, title, titleStyle).width);
  target.text(fui::makeRect(line.x, line.y, titleWidth, line.height), title, titleStyle);
  int x = line.x;
  if (titleWidth > 0) {
    x += titleWidth + GAP;
    target.fill(fui::makeRect(x, line.y + (line.height - DOT) / 2, DOT, DOT), INK, DOT / 2);
    x += DOT + GAP;
  }
  target.text(fui::makeRect(x, line.y, pageWidth + GAP, line.height), pageText, textStyle(NUMBERS));

  buildSlider(screen, fui::makeRect(line.x, rect.y + SLIDER_TOP, line.width, SLIDER_HEIGHT));
  buildTools(screen, fui::makeRect(line.x, rect.y + TOOLS_TOP, line.width, rect.bottom() - rect.y - TOOLS_TOP));
  buildRibbon(screen, fui::makeRect(rect.right() - 19 - RIBBON_WIDTH, rect.y, RIBBON_WIDTH, RIBBON_HEIGHT));
}

void NeoReaderUi::buildSlider(UiScreen& screen, const fui::Rect rect) {
  auto& target = screen.target();
  const fui::Rect prev = fui::makeRect(rect.x, rect.y, SLIDER_HEIGHT, SLIDER_HEIGHT);
  const fui::Rect next = fui::makeRect(rect.right() - SLIDER_HEIGHT, rect.y, SLIDER_HEIGHT, SLIDER_HEIGHT);
  target.stroke(prev, INK, 2, RADIUS);
  target.stroke(next, INK, 2, RADIUS);
  drawIcon(target, icon_sheet_prev_26, prev, INK);
  drawIcon(target, icon_sheet_next_26, next, INK);
  screen.frame().hit(prev, action(Event::PrevChapter), 0, fui::InputTouch);
  screen.frame().hit(next, action(Event::NextChapter), 0, fui::InputTouch);

  constexpr uint8_t TRACK_RADIUS = 12;
  const fui::Rect track = fui::makeRect(prev.right() + STEP_GAP, rect.y,
                                        next.x - prev.right() - 2 * STEP_GAP, SLIDER_HEIGHT);
  trackWidth = track.width;
  const int thumbX = track.x + readerSliderThumb(sheet.page, track.width, THUMB_WIDTH, sheet.pageCount);
  const fui::Rect thumb = fui::makeRect(thumbX, track.y, THUMB_WIDTH, SLIDER_HEIGHT);
  target.fill(fui::makeRect(track.x, track.y, thumb.right() - track.x, SLIDER_HEIGHT), INK, TRACK_RADIUS);
  target.stroke(track, INK, 2, TRACK_RADIUS);
  target.fill(thumb.inset(fui::Insets{2, 2, 2, 2}), PAPER, RADIUS);
  screen.frame().hit(track, action(Event::Scrub), 0, fui::InputTouch | fui::InputDrag);
}

void NeoReaderUi::buildRibbon(UiScreen& screen, const fui::Rect rect) {
  auto& target = screen.target();
  // A band with a notch cut into its lower end.
  const auto band = [&target](const fui::Rect r, const int notch, const fui::Paint paint, const fui::Paint cut) {
    target.fill(r, paint);
    target.triangle(fui::Point{r.x, r.bottom()},
                    fui::Point{fui::clampI16(r.x + r.width / 2), fui::clampI16(r.bottom() - notch)},
                    fui::Point{r.right(), r.bottom()}, cut);
  };
  band(rect, RIBBON_NOTCH, INK, PAPER);
  if (!sheet.bookmarked) {
    // The outline: 2 px at the sides, 3 along the slanted notch.
    band(fui::makeRect(rect.x + 2, rect.y + 2, rect.width - 4, rect.height - 5), RIBBON_NOTCH - 1, PAPER, INK);
    target.triangle(fui::Point{rect.x, rect.bottom()},
                    fui::Point{fui::clampI16(rect.x + rect.width / 2), fui::clampI16(rect.bottom() - RIBBON_NOTCH)},
                    fui::Point{rect.right(), rect.bottom()}, PAPER);
  }
  constexpr int REACH = 12;
  screen.frame().hit(fui::makeRect(rect.x - REACH, rect.y, rect.width + 2 * REACH, SHEET_CONTENT_TOP),
                     action(Event::Bookmark), 0, fui::InputTouch);
}

void NeoReaderUi::buildTools(UiScreen& screen, const fui::Rect rect) {
  struct Tool {
    StrId label;
    const freeink::Icon& icon;
  };
  static constexpr Tool TOOLS[TOOL_COUNT] = {
      {StrId::STR_TOOL_CONTENTS, icon_sheet_contents_28},  {StrId::STR_GROUP_APPEARANCE, icon_sheet_text_28},
      {StrId::STR_TOOL_ORIENTATION, icon_sheet_orientation_28}, {StrId::STR_TOOL_SYNC, icon_sheet_sync_28},
      {StrId::STR_TOOL_MORE, icon_sheet_more_28},
  };
  auto& target = screen.target();
  // The outer buttons line up with the slider, which leaves the labels more room
  // than equal shares of the row would.
  const int slotWidth = (rect.width - TOOL_BUTTON) / (TOOL_COUNT - 1);
  for (int i = 0; i < TOOL_COUNT; ++i) {
    const fui::Rect button = fui::makeRect(rect.x + i * slotWidth, rect.y, TOOL_BUTTON, TOOL_BUTTON);
    const fui::Rect slot =
        fui::makeRect(button.x + (TOOL_BUTTON - slotWidth) / 2, rect.y, slotWidth, rect.height);
    const bool focused = i == sheet.focusedTool;
    if (focused) {
      target.fill(button, INK, RADIUS);
      drawFocusRing(target, button);
    } else {
      target.stroke(button, INK, 2, RADIUS);
    }
    drawIcon(target, TOOLS[i].icon, button, focused ? PAPER : INK);
    // A long label may run a little past its slot.
    constexpr int OVERHANG = 16;
    const char* label = I18N.get(TOOLS[i].label);
    const auto style = textStyle(FONT_LIST_DETAIL, fui::TextAlign::Center);
    const int width = std::min<int>(target.measureText(style.font, label, style).width, slotWidth + OVERHANG);
    target.text(fui::makeRect(button.x + (TOOL_BUTTON - width) / 2, button.bottom() + TOOL_LABEL_GAP, width,
                              TOOL_LABEL_HEIGHT),
                label, style);
    screen.frame().hit(slot, action(Event::Tool), static_cast<int16_t>(i), fui::InputTouch);
  }
}

int NeoReaderUi::rowHeight() const { return sheet.tabCount > 0 || sheet.title ? PLAIN_ROW_HEIGHT : ICON_ROW_HEIGHT; }

int NeoReaderUi::fullRowHeight(const int index) const {
  return rowHeight() + (sheet.section && sheet.section(index) ? SECTION_HEIGHT : 0);
}

void NeoReaderUi::buildTabs(UiScreen& screen, const fui::Rect rect) {
  auto& target = screen.target();
  constexpr uint8_t PILL_RADIUS = BAR_HEIGHT / 2;
  target.stroke(rect, INK, 2, PILL_RADIUS);
  const int width = rect.width / sheet.tabCount;
  for (int i = 0; i < sheet.tabCount; ++i) {
    const bool active = i == sheet.activeTab;
    // The last tab takes the pixels the division leaves.
    const int right = i + 1 == sheet.tabCount ? rect.right() : rect.x + (i + 1) * width;
    const fui::Rect tab = fui::makeRect(rect.x + i * width, rect.y, right - rect.x - i * width, rect.height);
    if (active) target.fill(tab, INK, PILL_RADIUS);
    target.text(tab, sheet.tabs[i],
                fui::textStyleWithForeground(textStyle(FONT_LIST_LABEL, fui::TextAlign::Center), active ? PAPER : INK));
    screen.frame().hit(tab, action(Event::Tab), static_cast<int16_t>(i), fui::InputTouch);
  }
}

void NeoReaderUi::buildPanel(UiScreen& screen, const fui::Rect rect, const bool paged) {
  auto& target = screen.target();
  int top = rect.y + SHEET_CONTENT_TOP;
  const fui::Rect bar = fui::makeRect(rect.x + SIDE, top, rect.width - 2 * SIDE, BAR_HEIGHT);
  if (sheet.title) {
    const freeink::Icon& back = icon_sheet_back_28;
    drawIcon(target, back, fui::makeRect(bar.x, bar.y, back.w, bar.height), INK);
    auto style = textStyle(fui::GfxRendererTarget::FONT_BODY);
    style.bold = true;
    const int offset = back.w + 14;
    target.text(fui::makeRect(bar.x + offset, bar.y, bar.width - offset, bar.height), sheet.title, style);
    screen.frame().hit(bar, action(Event::Tab), TAB_BACK, fui::InputTouch);
  } else if (sheet.tabCount > 0) {
    buildTabs(screen, bar);
  }
  if (sheet.title || sheet.tabCount > 0) top += BAR_HEIGHT + BAR_GAP;

  // Pages hold whole rows, so walk the list once to find where each one starts.
  const int bottom = rect.bottom() - (paged ? FOOTER_HEIGHT : BOTTOM_PADDING);
  const int wanted = sheet.focusedRow >= 0 ? sheet.focusedRow : followRow;
  followRow = -1;
  const auto walk = [&](const auto& visit) {
    int y = top;
    int onPage = 0;
    for (int i = 0; i < sheet.rowCount; ++i) {
      const int height = fullRowHeight(i);
      if (y > top && y + height > bottom) {
        ++onPage;
        y = top;
      }
      visit(i, onPage, y, height);
      y += height;
    }
    return onPage + 1;
  };
  int wantedPage = -1;
  pages = walk([&](const int i, const int onPage, int, int) {
    if (i == wanted) wantedPage = onPage;
  });
  page = std::clamp(wantedPage >= 0 ? wantedPage : page, 0, pages - 1);

  walk([&](const int i, const int onPage, int y, int) {
    if (onPage != page) return;
    Row row;
    sheet.row(i, row);
    if (const char* section = sheet.section ? sheet.section(i) : nullptr) {
      const fui::Rect band = fui::makeRect(rect.x, y, rect.width, SECTION_HEIGHT);
      target.fill(band, fui::Paint::dither(fui::Color::LightGray));
      auto style = textStyle(FONT_LIST_DETAIL);
      style.bold = true;
      target.text(fui::makeRect(rect.x + SIDE, y, rect.width - 2 * SIDE, SECTION_HEIGHT), section, style);
      y += SECTION_HEIGHT;
    }
    const fui::Rect rowRect = fui::makeRect(rect.x, y, rect.width, rowHeight());
    // The next row's heading or the end of the page already ends this one.
    bool ruled = i + 1 < sheet.rowCount && y + rowHeight() + fullRowHeight(i + 1) <= bottom;
    if (ruled) ruled = fullRowHeight(i + 1) == rowHeight();
    const bool focused = i == sheet.focusedRow;
    drawRow(screen, rowRect, row, focused, ruled && !focused && i + 1 != sheet.focusedRow);
    screen.frame().hit(rowRect, action(Event::Row), static_cast<int16_t>(i), fui::InputTouch);
  });
  if (!paged) return;
  fui::Rect half = fui::makeRect(rect.x, bottom, rect.width, FOOTER_HEIGHT);
  drawPageFooter(target, half, page + 1, pages);
  half.width = fui::clampI16(half.width / 2);
  screen.frame().hit(half, action(Event::PrevChapter), 0, fui::InputTouch);
  half.x = half.right();
  screen.frame().hit(half, action(Event::NextChapter), 0, fui::InputTouch);
}

void NeoReaderUi::drawRow(UiScreen& screen, const fui::Rect rect, const Row& row, const bool focused,
                          const bool ruled) {
  auto& target = screen.target();
  const fui::Paint ink = focused ? PAPER : INK;
  constexpr int FOCUS_INSET = 8;
  if (focused) target.fill(rect.inset(fui::Insets{1, FOCUS_INSET, 1, FOCUS_INSET}), INK, 12);
  int left = rect.x + SIDE;
  int right = rect.right() - SIDE;
  if (ruled) target.fill(fui::makeRect(left, rect.bottom() - 1, right - left, 1), screen.theme().listSeparator);
  if (row.icon) {
    drawIcon(target, *row.icon, fui::makeRect(left, rect.y, row.icon->w, rect.height), ink);
    left += row.icon->w + 14;
  }
  constexpr int GAP = 10;
  if (row.toggle) {
    drawSwitch(target, right, rect.y + rect.height / 2, row.checked, ink, focused ? INK : PAPER);
    right -= 48 + GAP;
  } else {
    const freeink::Icon* mark = row.current ? &icon_sheet_check_26 : row.opens ? &icon_chevron_right_24 : nullptr;
    if (mark) {
      drawIcon(target, *mark, fui::makeRect(right - mark->w, rect.y, mark->w, rect.height), ink);
      right -= mark->w + GAP;
    }
    if (!row.value.empty()) {
      const auto style = fui::textStyleWithForeground(textStyle(FONT_LIST_DETAIL, fui::TextAlign::Right), ink);
      const int width = std::min<int>(target.measureText(style.font, row.value.c_str(), style).width,
                                      (right - left) * 55 / 100);
      target.text(fui::makeRect(right - width, rect.y, width, rect.height), row.value.c_str(), style);
      right -= width + GAP;
    }
  }
  const char* label = row.label;
  target.text(fui::makeRect(left, rect.y, right - left, rect.height), label,
              fui::textStyleWithForeground(textStyle(FONT_LIST_LABEL), ink));
}
