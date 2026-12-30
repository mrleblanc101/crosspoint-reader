#pragma once

#include <Epub.h>
#include <Epub/FootnoteEntry.h>

#include <memory>
#include <string>
#include <vector>

#include "ReaderContentsListActivity.h"

// The Footnotes tab: the links and notes of the page the reader is on. The book
// index does not hold a note's text, so each card names where it leads.
class EpubReaderFootnoteListActivity final : public ReaderContentsListActivity {
 public:
  EpubReaderFootnoteListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::shared_ptr<Epub> epub,
                                 const std::vector<FootnoteEntry>& notes, int spineIndex);

  void onEnter() override;

 private:
  int listCount() const override { return static_cast<int>(notes.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void describeCard(int index, Card& card) override;
  bool handleCustomInput() override { return handleTabButtons(); }
  void onBackButton() override;

  std::shared_ptr<Epub> epub;
  const std::vector<FootnoteEntry>& notes;  // the reader's, which outlives this screen
  const int spineIndex;                     // of that page
  std::vector<std::string> chapters;        // chapter each note leads to
};
