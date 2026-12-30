#include "LibraryPage.h"

#include <algorithm>

#include "UITheme.h"
#include "UiAppHelpers.h"
#include "util/BookProgress.h"
#include "util/BookThumbnail.h"

namespace fui = freeink::ui;
using library_page::View;

static_assert(library_page::MAX_GRID_BOOKS <= HomeCoverCache::MAX_COVERS);

namespace {
const fui::Paint INK = fui::Paint::solid(fui::Color::Black);

fui::TextStyle textStyle(const fui::FontId font, const fui::TextAlign align, const fui::Color color) {
  fui::TextStyle style;
  style.font = font;
  style.align = align;
  style.color = color;
  return style;
}
}  // namespace

LibraryPage::LibraryPage(GfxRenderer& renderer) : coverCache(renderer, HomeCoverCache::Style::Small) {
  if (UITheme::supportsCoverGrid()) coverCache.begin();
}

bool LibraryPage::layOut(const fui::Rect newArea, const View view) {
  const bool sameArea =
      area.x == newArea.x && area.y == newArea.y && area.width == newArea.width && area.height == newArea.height;
  if (sameArea && layout.view == view) return false;
  area = newArea;
  layout = library_page::compute(newArea, view);
  coverCache.setStyle(layout.grid() ? HomeCoverCache::Style::Plain : HomeCoverCache::Style::Small);
  return true;
}

int LibraryPage::thumbHeight() const { return HomeCoverCache::thumbHeight(layout.cover(0).height); }

void LibraryPage::clear() {
  count = 0;
  coverCache.invalidate();
}

void LibraryPage::add(Book&& book) {
  if (count >= layout.slots) return;
  Slot& slot = shown[count++];
  slot.book = std::move(book);
  slot.progress = static_cast<int8_t>(loadBookProgress(slot.book.path));
  slot.coverPath = book_thumbnail::pathTemplate(slot.book.path);
  slot.thumbPath = UITheme::getCoverThumbPath(slot.coverPath, thumbHeight());
}

bool LibraryPage::isCoverMissing(const int slot) const {
  return slot < count && book_thumbnail::missing(shown[slot].book.path, shown[slot].coverPath, thumbHeight());
}

void LibraryPage::makeCover(const int slot) {
  Slot& target = shown[slot];
  book_thumbnail::make(target.book.path, target.coverPath, thumbHeight());
  target.thumbPath = UITheme::getCoverThumbPath(target.coverPath, thumbHeight());
  coverCache.invalidate(slot);
}

void LibraryPage::draw(UiAppHost::UiScreen& screen, const Input& input) {
  coverCache.prepare();
  for (int slot = 0; slot < count; ++slot) {
    if (layout.grid()) {
      drawTile(screen, slot, input);
    } else {
      drawRow(screen, slot, input);
    }
  }
  // Last, so that no cover snapshot holds a part of the ring or erases it.
  const int selected = input.selectedEntry - input.firstEntry;
  if (layout.grid() && input.selectedEntry >= 0 && selected >= 0 && selected < count) drawRing(screen, selected);
}

void LibraryPage::drawRing(UiAppHost::UiScreen& screen, const int slot) {
  using namespace library_page;
  constexpr int WIDTH = 3;
  constexpr int RADIUS = 10;
  constexpr int BELOW = 10;
  const fui::Rect cover = layout.cover(slot);
  screen.target().stroke(fui::makeRect(cover.x - RING_SIDE, cover.y - RING_TOP, cover.width + 2 * RING_SIDE,
                                       RING_TOP + cover.height + layout.captionHeight() + BELOW),
                         INK, WIDTH, RADIUS);
}

void LibraryPage::drawRow(UiAppHost::UiScreen& screen, const int slot, const Input& input) {
  constexpr int RADIUS = 12;
  constexpr int PADDING = 14;
  constexpr int DETAIL_HEIGHT = 20;
  constexpr int DETAIL_GAP = 10;
  auto& target = screen.target();
  const Slot& item = shown[slot];
  const int entry = input.firstEntry + slot;
  const bool selected = entry == input.selectedEntry;
  const fui::Color ink = selected ? fui::Color::White : fui::Color::Black;
  const fui::Rect row = layout.slot(slot);
  const fui::Rect cover = layout.cover(slot);

  screen.frame().hit(row, input.action, static_cast<int16_t>(entry), fui::InputTouch | fui::InputLongPress);
  if (selected) target.fill(row, INK, RADIUS);
  coverCache.paint(cover, slot, item.thumbPath, selected ? fui::Color::Black : fui::Color::White);

  int right = row.right() - PADDING;
  if (input.reveal && input.reveal->index == entry) {
    constexpr int INSET = 8;
    const fui::Rect touch = fui::makeRect(row.right() - input.reveal->width, row.y, input.reveal->width, row.height);
    const fui::Rect button = touch.inset(fui::Insets{INSET, INSET, INSET, INSET});
    target.fill(button, fui::Paint::solid(fui::Color::White), RADIUS);
    target.stroke(button, INK, 1, RADIUS);
    target.bitmap(button, input.reveal->icon, fui::BitmapMode::Center);
    screen.frame().hit(touch, input.reveal->action, static_cast<int16_t>(entry), fui::InputTouch);
    right = touch.x;
  }

  const int left = cover.right() + PADDING;
  const int width = right - left;
  auto title = textStyle(FONT_LIST_LABEL, fui::TextAlign::Left, ink);
  title.maxLines = 2;
  const int titleHeight =
      fui::measureWrappedText(target, item.book.title.c_str(), title, static_cast<int16_t>(width)).height;
  const int top = row.y + (row.height - titleHeight - DETAIL_HEIGHT) / 2;
  target.text(fui::makeRect(left, top, width, titleHeight), item.book.title.c_str(), title);

  char buffer[8];
  const char* progress = coverProgressLabel(item.progress, item.book.opened, buffer);
  fui::Rect detail = fui::makeRect(left, top + titleHeight, width, DETAIL_HEIGHT);
  if (progress) {
    const auto style = textStyle(FONT_LIST_DETAIL, fui::TextAlign::Right, ink);
    target.text(detail, progress, style);
    detail.width = fui::clampI16(detail.width - target.measureText(style.font, progress, style).width - DETAIL_GAP);
  }
  target.text(detail, item.book.author.c_str(), textStyle(FONT_LIST_DETAIL, fui::TextAlign::Left, ink));
}

void LibraryPage::drawTile(UiAppHost::UiScreen& screen, const int slot, const Input& input) {
  using namespace library_page;
  auto& target = screen.target();
  const Slot& item = shown[slot];
  const int entry = input.firstEntry + slot;
  const fui::Rect cover = layout.cover(slot);

  fui::Rect touch = cover;
  touch.height = fui::clampI16(cover.height + layout.captionHeight());
  screen.frame().hit(touch, input.action, static_cast<int16_t>(entry), fui::InputTouch | fui::InputLongPress);

  coverCache.paint(cover, slot, item.thumbPath);
  char buffer[8];
  if (const char* progress = coverProgressLabel(item.progress, item.book.opened, buffer)) {
    drawCoverBadge(target, cover, progress);
  }

  const int x = cover.x + (cover.width - layout.captionWidth) / 2;
  int y = cover.bottom() + CAPTION_GAP;
  target.text(fui::makeRect(x, y, layout.captionWidth, TITLE_HEIGHT), item.book.title.c_str(),
              textStyle(FONT_LIST_LABEL, fui::TextAlign::Center, fui::Color::Black));
  if (layout.authors) {
    y += TITLE_HEIGHT;
    target.text(fui::makeRect(x, y, layout.captionWidth, AUTHOR_HEIGHT), item.book.author.c_str(),
                textStyle(FONT_LIST_DETAIL, fui::TextAlign::Center, fui::Color::Black));
  }
}
