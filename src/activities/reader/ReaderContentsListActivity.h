#pragma once

#include <FreeInkUIIcon.h>

#include <string>

#include "activities/UiListActivity.h"

// Base of the reader's Contents, Bookmarks, Clippings and Footnotes lists. On
// themes with ThemeMetrics::readerSheets they are one screen: the book's title
// on top, four tabs at the bottom, and entries drawn as cards. Choosing a tab
// closes the list with a ContentsTabResult. Other themes keep plain lists.
class ReaderContentsListActivity : public UiListActivity {
 public:
  void onEnter() override;

 protected:
  static constexpr freeink::ui::ActionId ACTION_CONTENTS_TAB = ACTION_USER;

  // One card: a line with the chapter, then the entry's own text.
  struct Card {
    const freeink::Icon* icon = nullptr;
    const char* number = nullptr;  // in a circle, in place of the icon
    const char* title = "";
    const char* meta = nullptr;
    const char* text = nullptr;
    bool quote = false;  // bar beside the text
  };

  ReaderContentsListActivity(const char* name, GfxRenderer& renderer, MappedInputManager& mappedInput,
                             ReaderContentsTab tab, std::string bookTitle, bool wantsTouchLongPress = false);

  static bool tabbed();
  // Left and Right change the tab. Call it once the screen's own popups are done.
  bool handleTabButtons();
  // Takes the bottom of the screen for the tabs. Call before the list is laid out.
  void buildTabs(UiScreen& screen);
  // The cards on screen, with `textLines` lines of text each.
  void buildCards(UiScreen& screen, int textLines);
  // Beside a list that overflows `area`, in the margin right of its rows.
  static void drawScrollBar(UiScreen& screen, freeink::ui::Rect area, int first, int visible, int count);
  virtual void describeCard(int index, Card& card) {}
  void drawEmpty(UiScreen& screen, const freeink::Icon& icon, const char* message, const char* detail = nullptr) const;
  void drawFooter() override;
  // The tabs are at the bottom, so these lists show a scroll bar.
  bool usesPageFooter() const override { return !tabbed(); }
  const char* headerTitle() const override { return bookTitle.c_str(); }

 private:
  static void tabTrampoline(const freeink::ui::ActionEvent& event, void* user);
  void openTab(int index);
  void drawCard(freeink::ui::DrawTarget& target, freeink::ui::Rect rect, const Card& card, bool focused) const;

  const ReaderContentsTab tab;
  const std::string bookTitle;
};
