#include "EpubReaderFootnoteListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstring>

#include "components/icons/readerSheetIcons.h"

EpubReaderFootnoteListActivity::EpubReaderFootnoteListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                               std::shared_ptr<Epub> epub,
                                                               const std::vector<FootnoteEntry>& notes, const int spineIndex)
    : ReaderContentsListActivity("EpubReaderFootnotes", renderer, mappedInput, ReaderContentsTab::Footnotes,
                                 epub->getTitle()),
      epub(std::move(epub)),
      notes(notes),
      spineIndex(spineIndex) {}

void EpubReaderFootnoteListActivity::onEnter() {
  chapters.clear();
  chapters.reserve(notes.size());
  // Endnotes mostly share one file, and finding it reads the book's file list
  // from the SD card: look each file up once in a row.
  std::string file;
  std::string chapter;
  for (const auto& note : notes) {
    std::string target(note.href, strcspn(note.href, "#"));
    if (chapters.empty() || target != file) {
      const int spine = target.empty() ? spineIndex : epub->resolveHrefToSpineIndex(target);
      const int toc = spine >= 0 ? epub->getTocIndexForSpineIndex(spine) : -1;
      if (spine == spineIndex) {
        chapter = tr(STR_FOOTNOTE_SAME_CHAPTER);
      } else {
        chapter = toc >= 0 ? epub->getTocItem(toc).title : std::string(tr(STR_UNNAMED));
      }
      file = std::move(target);
    }
    chapters.push_back(chapter);
  }
  ReaderContentsListActivity::onEnter();
}

void EpubReaderFootnoteListActivity::describeCard(const int index, Card& card) {
  // A note's mark fits in the circle; the words of a link do not.
  constexpr size_t MARK_LENGTH = 3;
  const char* label = notes[index].number;
  if (strlen(label) <= MARK_LENGTH) {
    card.number = label;
    card.title = chapters[index].c_str();
  } else {
    card.icon = &icon_sheet_footnote_26;
    card.title = label;
  }
}

void EpubReaderFootnoteListActivity::buildScreen(UiScreen& screen) {
  screen.setContentMarginFromScreen(safeAreaContentMargin(renderer));
  buildTabs(screen);
  if (notes.empty()) {
    drawEmpty(screen, icon_sheet_footnote_48, tr(STR_NO_FOOTNOTES));
  } else {
    buildCards(screen, 0);
  }
}

void EpubReaderFootnoteListActivity::activateIndex(const int index) {
  app.clearTapFlash();
  setResult(FootnoteResult{notes[index].href});
  finish();
}

void EpubReaderFootnoteListActivity::onBackButton() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}
