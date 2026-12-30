#pragma once

#include <FreeInkUI.h>

#include <array>
#include <string>

#include "HomeCoverCache.h"
#include "LibraryPageLayout.h"
#include "UiAppHost.h"

// One page of Library books on themes with ThemeMetrics::libraryCovers: a cover
// grid, or a list with small covers. LibraryListActivity decides which books
// are on it and what a tap does. Render task only.
class LibraryPage {
 public:
  struct Book {
    std::string path;
    std::string title;
    std::string author;
    bool opened = false;  // still listed as a recent book
  };

  explicit LibraryPage(GfxRenderer& renderer);

  // Works out the slots for this area. True when they changed, so the books
  // and their covers must be set again.
  bool layOut(freeink::ui::Rect area, library_page::View view);
  int slots() const { return layout.slots; }

  // The books of the page, up to slots() of them, set one by one and in order.
  void clear();
  void add(Book&& book);

  struct Input {
    freeink::ui::ActionId action;  // taps and holds; the value is the entry
    int firstEntry;
    int selectedEntry;                            // -1 without a visible selection
    const freeink::ui::ListRevealAction* reveal;  // list rows only, may be null
  };
  void draw(UiAppHost::UiScreen& screen, const Input& input);

  bool isCoverMissing(int slot) const;
  void makeCover(int slot);

 private:
  struct Slot {
    Book book;
    std::string coverPath;  // a book_thumbnail::pathTemplate()
    std::string thumbPath;  // the file for this layout's size
    int8_t progress = -1;
  };
  int thumbHeight() const;
  void drawRow(UiAppHost::UiScreen& screen, int slot, const Input& input);
  void drawTile(UiAppHost::UiScreen& screen, int slot, const Input& input);
  void drawRing(UiAppHost::UiScreen& screen, int slot);

  HomeCoverCache coverCache;
  library_page::Layout layout;
  freeink::ui::Rect area{};
  std::array<Slot, library_page::MAX_BOOKS> shown;
  int count = 0;
};
