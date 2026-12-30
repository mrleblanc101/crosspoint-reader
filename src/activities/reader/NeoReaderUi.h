#pragma once

#include <FreeInkUI.h>
#include <FreeInkUIIcon.h>

#include <functional>
#include <string>

#include "ReaderToolbarUi.h"

class GfxRenderer;

// The reader sheets of themes with ThemeMetrics::readerSheets, over the darkened
// page: the menu (chapter line, page slider, five tools, bookmark ribbon) and
// the panels (a list of rows, under tabs or a title with a back arrow). In a
// panel, PrevChapter and NextChapter are the page footer's chevrons.
class NeoReaderUi final : public ReaderToolbarUi {
 public:
  static constexpr int TOOL_CONTENTS = 0;
  static constexpr int TOOL_TEXT = 1;
  static constexpr int TOOL_ORIENTATION = 2;
  static constexpr int TOOL_SYNC = 3;
  static constexpr int TOOL_MORE = 4;
  static constexpr int TOOL_COUNT = 5;
  static constexpr int MAX_TABS = 4;
  // Event::Tab value of the back arrow beside a panel's title.
  static constexpr int TAB_BACK = -1;

  struct Row {
    const char* label = nullptr;
    std::string value;
    const freeink::Icon* icon = nullptr;
    bool opens = false;    // chevron: the row opens a list or a screen
    bool current = false;  // check: the choice in use
    bool toggle = false;
    bool checked = false;
  };

  struct SheetModel {
    // Menu
    const char* chapterTitle = nullptr;
    int page = 0;  // from 0
    int pageCount = 1;
    int bookPercent = 0;
    bool bookmarked = false;
    int focusedTool = -1;  // -1 = none shown
    // Panel
    bool panel = false;
    const char* title = nullptr;  // with a back arrow; null = tabs, if any
    const char* tabs[MAX_TABS] = {};
    int tabCount = 0;
    int activeTab = 0;
    int rowCount = 0;
    int focusedRow = -1;   // -1 = none shown
    int maxHeightPercent = 85;
    std::function<void(int, Row&)> row;
    // Heading above a row, or null. Unset for panels without sections.
    std::function<const char*(int)> section;
  };

  explicit NeoReaderUi(GfxRenderer& renderer) : ReaderToolbarUi(renderer), renderer(renderer) {}

  void setSheet(SheetModel model) { sheet = std::move(model); }
  // Opens the panel's next build on the page that holds `row`.
  void showRow(const int row) { followRow = row; }
  // Turns the panel's page; false at the ends.
  bool stepPage(int direction);
  // Chapter page for a Scrub event.
  int sliderPage(int permille) const;

 private:
  void build(UiScreen& screen) override;
  void buildMenu(UiScreen& screen, freeink::ui::Rect rect);
  void buildSlider(UiScreen& screen, freeink::ui::Rect rect);
  void buildRibbon(UiScreen& screen, freeink::ui::Rect rect);
  void buildTools(UiScreen& screen, freeink::ui::Rect rect);
  void buildPanel(UiScreen& screen, freeink::ui::Rect rect, bool paged);
  void buildTabs(UiScreen& screen, freeink::ui::Rect rect);
  void drawRow(UiScreen& screen, freeink::ui::Rect rect, const Row& row, bool focused, bool ruled);
  int rowHeight() const;
  // Height of the row with its section heading.
  int fullRowHeight(int index) const;
  // Puts a scrim over the page and the sheet's frame at the bottom; returns the sheet.
  freeink::ui::Rect openSheet(UiScreen& screen, int height);

  GfxRenderer& renderer;
  SheetModel sheet;
  int trackWidth = 0;
  int page = 0;
  int pages = 1;
  int followRow = -1;
};
