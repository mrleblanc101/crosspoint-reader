// EpubReaderActivity's menu and panels on themes with ThemeMetrics::readerSheets.

#include <GfxRenderer.h>
#include <HalFrontlight.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "EpubReaderActivity.h"
#include "EpubReaderBookmarksActivity.h"
#include "EpubReaderChapterSelectionActivity.h"
#include "EpubReaderClippingListActivity.h"
#include "EpubReaderFootnoteListActivity.h"
#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SettingLabels.h"
#include "components/UITheme.h"
#include "components/icons/readerSheetIcons.h"
#include "util/ButtonNavigator.h"
#include "util/FocusHighlight.h"

using MA = EpubReaderMenuActivity::MenuAction;

namespace {
constexpr StrId TILT_IDS[] = {StrId::STR_STATE_OFF, StrId::STR_NORMAL, StrId::STR_INVERTED};
static_assert(std::size(TILT_IDS) == CrossPointSettings::TILT_PAGE_TURN_COUNT);

bool turnsPages(const MA action) {
  return action == MA::AUTO_PAGE_TURN || action == MA::TILT_PAGE_TURN || action == MA::BLUETOOTH;
}

const freeink::Icon& iconFor(const MA action) {
  switch (action) {
    case MA::AUTO_PAGE_TURN:
      return icon_sheet_timer_26;
    case MA::TILT_PAGE_TURN:
      return icon_sheet_tilt_26;
    case MA::BLUETOOTH:
      return icon_sheet_bluetooth_26;
    case MA::GO_TO_PERCENT:
      return icon_sheet_percent_26;
    case MA::SYNC:
      return icon_sheet_sync_26;
    case MA::SCREENSHOT:
      return icon_sheet_screenshot_26;
    case MA::DISPLAY_QR:
      return icon_sheet_qr_26;
    case MA::DELETE_CACHE:
      return icon_sheet_delete_26;
    case MA::TOGGLE_BOOKMARK:
      return icon_sheet_bookmark_26;
    case MA::SAVE_CLIPPING:
      return icon_sheet_clipping_26;
    case MA::DICTIONARY:
      return icon_sheet_lookup_26;
    case MA::NIGHT_MODE:
      return icon_sheet_night_26;
    case MA::FRONTLIGHT:
      return icon_sheet_light_26;
    case MA::GO_HOME:
      return icon_sheet_home_26;
    default:
      return icon_sheet_more_26;
  }
}
}  // namespace

bool EpubReaderActivity::usesReaderSheets() { return UITheme::getInstance().getMetrics().readerSheets; }

bool EpubReaderActivity::prepareSheet(const Overlay target) {
  if (overlay == Overlay::None && (showBookmarkMessage || showClippingMessage || showDictionaryMessage)) {
    // Its timer does not run under a sheet, so the message would stay on the page.
    showBookmarkMessage = showClippingMessage = showDictionaryMessage = false;
    pageBufferStale = true;
  }
  if (overlay == Overlay::None && isAtEndOfBook()) {
    // The end screen has no chapter or page for the menu: go back to the last one.
    RenderLock lock;
    if (section) {
      currentSpineIndex = epub->getSpineItemsCount() - 1;  // the section is still that chapter's
    } else {
      onReturnFromEndOfBook();
    }
    pageBufferStale = true;
  }
  if (target == Overlay::Text) {
    if (!textPanel) textPanel = makeUniqueNoThrow<ReaderTextPanel>(sdFontSystem.registry());
    if (!textPanel) {
      LOG_ERR("ERS", "OOM: text settings panel");
      return false;
    }
    textPanel->reset();
  } else if (target == Overlay::More) {
    moreActionsOpen = false;
    buildSheetActions();
  }
  sheetUi().showRow(0);
  return true;
}

// The common actions first; the rest, which also have a gesture or a button of
// their own on most readers, one level down.
void EpubReaderActivity::buildSheetActions() {
  static constexpr EpubReaderMenuActivity::MenuItem COMMON[] = {
      {MA::AUTO_PAGE_TURN, StrId::STR_AUTO_PAGE_TURN},  {MA::TILT_PAGE_TURN, StrId::STR_TILT_PAGE_TURN},
      {MA::BLUETOOTH, StrId::STR_BT_PAGE_TURNER},       {MA::GO_TO_PERCENT, StrId::STR_GO_TO_PERCENT},
      {MA::SYNC, StrId::STR_SYNC_PROGRESS},             {MA::SCREENSHOT, StrId::STR_SCREENSHOT_BUTTON},
      {MA::DISPLAY_QR, StrId::STR_DISPLAY_QR},          {MA::DELETE_CACHE, StrId::STR_DELETE_CACHE},
      {MA::MORE_ACTIONS, StrId::STR_MORE_ACTIONS},
  };
  static constexpr EpubReaderMenuActivity::MenuItem MORE[] = {
      {MA::TOGGLE_BOOKMARK, StrId::STR_TOGGLE_BOOKMARK}, {MA::SAVE_CLIPPING, StrId::STR_SAVE_CLIPPING},
      {MA::DICTIONARY, StrId::STR_LOOKUP},               {MA::NIGHT_MODE, StrId::STR_NIGHT_MODE},
      {MA::FRONTLIGHT, StrId::STR_FRONTLIGHT},           {MA::GO_HOME, StrId::STR_GO_HOME_BUTTON},
  };
  // The list menu knows which actions this reader and this book have.
  std::vector<EpubReaderMenuActivity::MenuItem> available;
  EpubReaderMenuActivity::buildMenuItems(available, false, false, false);
  const auto offered = [&available](const MA action) {
    if (action == MA::MORE_ACTIONS) return true;
    if (action == MA::TILT_PAGE_TURN) return halTiltSensor.isAvailable();
    return std::any_of(available.begin(), available.end(), [action](const auto& item) { return item.action == action; });
  };
  RenderLock lock;  // the render task reads the rows
  moreItems.clear();
  const auto add = [this, &offered](const auto& items) {
    for (const auto& item : items) {
      if (offered(item.action)) moreItems.push_back(item);
    }
  };
  if (!moreActionsOpen) {
    add(COMMON);
    return;
  }
  add(MORE);
  // Actions the list menu gained since, so that they are not lost here. The first
  // group has a tool or a Contents tab.
  const auto listed = [](const auto& items, const MA action) {
    return std::any_of(std::begin(items), std::end(items), [action](const auto& item) { return item.action == action; });
  };
  for (const auto& item : available) {
    if (item.action == MA::SELECT_CHAPTER || item.action == MA::TEXT_SETTINGS || item.action == MA::ROTATE_SCREEN) {
      continue;
    }
    if (!listed(COMMON, item.action) && !listed(MORE, item.action)) moreItems.push_back(item);
  }
}

void EpubReaderActivity::describeActions(NeoReaderUi::SheetModel& model) {
  model.panel = true;
  model.rowCount = static_cast<int>(moreItems.size());
  if (moreActionsOpen) {
    model.title = tr(STR_MORE_ACTIONS);
  } else {
    model.section = [this](const int i) -> const char* {
      const bool pageTurn = turnsPages(moreItems[i].action);
      if (i > 0 && pageTurn == turnsPages(moreItems[i - 1].action)) return nullptr;
      return pageTurn ? tr(STR_PAGE_TURN) : tr(STR_TOOL_MORE);
    };
  }
  model.row = [this](const int i, NeoReaderUi::Row& row) {
    const MA action = moreItems[i].action;
    row.label = I18N.get(moreItems[i].labelId);
    row.icon = &iconFor(action);
    switch (action) {
      case MA::NIGHT_MODE:
        row.toggle = true;
        row.checked = SETTINGS.screenInverted;
        break;
      case MA::BLUETOOTH:
        row.toggle = true;
        row.checked = SETTINGS.ble.enabled;
        break;
      case MA::FRONTLIGHT:
        row.toggle = true;
        row.checked = Frontlight.isOn();
        break;
      case MA::TILT_PAGE_TURN:
        row.value = I18N.get(TILT_IDS[SETTINGS.tiltPageTurn % std::size(TILT_IDS)]);
        break;
      case MA::GO_TO_PERCENT:
        row.value = std::to_string(pageEndPercent()) + "%";
        break;
      case MA::MORE_ACTIONS:
        row.opens = true;
        break;
      default:
        row.value = moreRowValue(i);
        break;
    }
  };
}

void EpubReaderActivity::renderSheet() {
  const bool cursorVisible = panelCursorShown && focus_highlight::visible();
  NeoReaderUi::SheetModel model;
  std::string chapterTitle;  // the model points at it until render() returns
  const char* left = tr(STR_DIR_UP);
  const char* right = tr(STR_DIR_DOWN);
  if (overlay == Overlay::Toolbar) {
    chapterTitle = currentChapterTitle();
    model.chapterTitle = chapterTitle.c_str();
    model.page = section->currentPage;
    model.pageCount = section->estimatedTotalPages();
    model.bookPercent = pageEndPercent();
    model.bookmarked = currentPageBookmarked;
    if (cursorVisible) model.focusedTool = focusedTool;
    left = tr(STR_DIR_LEFT);
    right = tr(STR_DIR_RIGHT);
  } else {
    if (overlay == Overlay::Text && textPanel) {
      textPanel->describe(model);
      if (!textPanel->listOpen()) {
        left = tr(STR_DIR_LEFT);
        right = tr(STR_DIR_RIGHT);
      }
    } else {
      describeActions(model);
    }
    if (cursorVisible) model.focusedRow = panelIndex;
  }
  sheetUi().setSheet(std::move(model));
  sheetUi().render();
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), left, right);
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

int EpubReaderActivity::sheetRowCount() const {
  return overlay == Overlay::Text ? (textPanel ? textPanel->rowCount() : 0) : static_cast<int>(moreItems.size());
}

void EpubReaderActivity::handleSheetInput() {
  const auto routed = toolbarUi->route(mappedInput);
  if (overlay == Overlay::Toolbar) {
    handleSheetMenuInput(routed);
  } else {
    handleSheetPanelInput(routed);
  }
}

void EpubReaderActivity::handleSheetMenuInput(const ReaderToolbarUi::Routed& routed) {
  using Event = ReaderToolbarUi::Event;
  using Button = MappedInputManager::Button;
  switch (routed.event) {
    case Event::Dismiss:
      closeOverlayToPage();
      return;
    case Event::Tool:
      runSheetTool(routed.value);
      return;
    case Event::PrevChapter:
      gotoSpine(currentSpineIndex - 1);
      return;
    case Event::NextChapter:
      gotoSpine(currentSpineIndex + 1);
      return;
    case Event::Scrub:
      gotoChapterPage(sheetUi().sliderPage(routed.permille));
      return;
    case Event::Bookmark:
      toggleSheetBookmark();
      return;
    default:
      break;
  }
  if (routed.routed) return;

  if (mappedInput.wasReleased(Button::Back)) {
    closeOverlayToPage();
  } else if (mappedInput.wasReleased(Button::Confirm)) {
    runSheetTool(focusedTool);
  } else if (mappedInput.wasReleased(Button::Left) || mappedInput.wasReleased(Button::Right)) {
    const int step = mappedInput.wasReleased(Button::Right) ? 1 : NeoReaderUi::TOOL_COUNT - 1;
    focusedTool = (focusedTool + step) % NeoReaderUi::TOOL_COUNT;
    panelCursorShown = true;
    redrawOverlay();
  } else if (mappedInput.wasReleased(Button::Up)) {
    gotoSpine(currentSpineIndex - 1);
  } else if (mappedInput.wasReleased(Button::Down)) {
    gotoSpine(currentSpineIndex + 1);
  }
}

void EpubReaderActivity::runSheetTool(const int tool) {
  focusedTool = tool;
  switch (tool) {
    case NeoReaderUi::TOOL_CONTENTS:
      runOverlayAction(MA::SELECT_CHAPTER);
      return;
    case NeoReaderUi::TOOL_TEXT:
      openOverlay(Overlay::Text);
      return;
    case NeoReaderUi::TOOL_ORIENTATION:
      runOverlayAction(MA::ROTATE_SCREEN);
      return;
    case NeoReaderUi::TOOL_SYNC: {
      moreActionsOpen = false;
      buildSheetActions();
      const bool canSync =
          std::any_of(moreItems.begin(), moreItems.end(), [](const auto& item) { return item.action == MA::SYNC; });
      if (canSync) {
        runOverlayAction(MA::SYNC);
        return;
      }
      const char* options[] = {tr(STR_OK_BUTTON)};
      overlayPopup.showMessage(tr(STR_NO_CREDENTIALS_MSG), tr(STR_KOREADER_SETUP_HINT), options, 1,
                               OptionPopup::NO_CURRENT_OPTION, [](int) {});
      paintOverlayPopup();
      return;
    }
    case NeoReaderUi::TOOL_MORE:
      openOverlay(Overlay::More);
      return;
    default:
      return;
  }
}

void EpubReaderActivity::gotoChapterPage(const int page) {
  {
    RenderLock lock;
    if (!section || page == section->currentPage) return;
    if (page < section->currentPage) bookFinished = false;  // going back resumes reading
    clearDeferredReposition();
    // Past the pages laid out so far, the next render builds on until this one.
    section->currentPage = page;
    pendingTurnDirection = 0;
  }
  requestUpdate();
}

void EpubReaderActivity::toggleSheetBookmark() {
  toggleBookmark();
  {
    // The page's status bar shows bookmarks too: have it drawn again when the
    // menu closes or a panel opens, not for the ribbon alone.
    RenderLock lock;
    discardOverlayPage();
    pageBufferStale = true;
  }
  redrawOverlay();
}

// Moves the cursor, which shows from the first press on.
void EpubReaderActivity::moveSheetRow(const int row) {
  panelIndex = row;
  panelCursorShown = true;
  redrawOverlay();
}

void EpubReaderActivity::activateSheetRow(const int row) {
  if (row < 0 || row >= sheetRowCount()) return;
  panelIndex = row;
  if (overlay == Overlay::More) {
    const MA action = moreItems[row].action;
    if (action == MA::MORE_ACTIONS) {
      moreActionsOpen = true;
      buildSheetActions();
      panelIndex = 0;
      sheetUi().showRow(0);
      repaintOverlay();
    } else if (action == MA::TILT_PAGE_TURN) {
      overlayPopup.show(StrId::STR_TILT_PAGE_TURN, TILT_IDS, static_cast<int>(std::size(TILT_IDS)),
                        SETTINGS.tiltPageTurn, [](const int option) {
                          SETTINGS.tiltPageTurn = static_cast<uint8_t>(option);
                          SETTINGS.saveToFile();
                        });
      paintOverlayPopup();
    } else {
      runOverlayAction(action);
    }
    return;
  }
  ReaderTextPanel::Change change;
  {
    RenderLock lock;
    change = textPanel->activate(row);
    if (change == ReaderTextPanel::Change::View) {
      panelIndex = textPanel->initialRow();
      sheetUi().showRow(panelIndex);
    }
  }
  if (change == ReaderTextPanel::Change::Settings) {
    applyTextSettingLive();
  } else if (change == ReaderTextPanel::Change::View) {
    repaintOverlay();
  }
}

// One step back: a list to its tab, More Actions to More, a panel to the menu.
void EpubReaderActivity::leaveSheetPanel() {
  if (overlay == Overlay::Text) {
    RenderLock lock;
    if (textPanel->back() == ReaderTextPanel::Change::None) overlay = Overlay::Toolbar;
  } else if (moreActionsOpen) {
    moreActionsOpen = false;
    buildSheetActions();
  } else {
    overlay = Overlay::Toolbar;
  }
  panelIndex = 0;
  sheetUi().showRow(0);
  repaintOverlay();
}

void EpubReaderActivity::handleSheetPanelInput(const ReaderToolbarUi::Routed& routed) {
  using Event = ReaderToolbarUi::Event;
  using Button = MappedInputManager::Button;
  const int count = sheetRowCount();
  const auto turnPage = [this](const int direction) {
    if (!sheetUi().stepPage(direction)) return;
    panelCursorShown = false;
    redrawOverlay();
  };
  const auto showTab = [this](const auto& change) {
    {
      RenderLock lock;
      if (change() == ReaderTextPanel::Change::None) return;
      panelIndex = 0;
      sheetUi().showRow(0);
    }
    repaintOverlay();
  };

  switch (routed.event) {
    case Event::Dismiss:
      leaveSheetPanel();
      return;
    case Event::Tab:
      if (routed.value == NeoReaderUi::TAB_BACK) {
        leaveSheetPanel();
      } else {
        showTab([this, &routed] { return textPanel->selectTab(routed.value); });
      }
      return;
    case Event::PrevChapter:
      turnPage(-1);
      return;
    case Event::NextChapter:
      turnPage(1);
      return;
    case Event::Row:
      if (routed.value < 0) return;
      panelCursorShown = false;
      activateSheetRow(routed.value);
      return;
    default:
      break;
  }
  // Before the routed-frame return: a swipe's frames count as routed.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    turnPage(swipe == MappedInputManager::SwipeDir::Up ? 1 : -1);
    return;
  }
  if (routed.routed) return;

  if (mappedInput.wasReleased(Button::Back)) {
    leaveSheetPanel();
    return;
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    activateSheetRow(panelIndex);
    return;
  }

  const bool tabs = overlay == Overlay::Text && textPanel && !textPanel->listOpen();
  if (tabs && (mappedInput.wasReleased(Button::Left) || mappedInput.wasReleased(Button::Right))) {
    const int direction = mappedInput.wasReleased(Button::Right) ? 1 : -1;
    panelCursorShown = true;
    showTab([this, direction] { return textPanel->stepTab(direction); });
    return;
  }
  if (count <= 0) return;

  // A press steps one row; a hold jumps ten at once, and its release is spent.
  const auto down = [&](const auto& state) { return state(Button::Down) || (!tabs && state(Button::Right)); };
  const auto up = [&](const auto& state) { return state(Button::Up) || (!tabs && state(Button::Left)); };
  const auto pressed = [this](const Button button) { return mappedInput.isPressed(button); };
  const auto released = [this](const Button button) { return mappedInput.wasReleased(button); };
  if (!panelHoldJumped && (down(pressed) || up(pressed)) && mappedInput.getHeldTime() >= PANEL_HOLD_MS) {
    panelHoldJumped = true;
    moveSheetRow(std::clamp(panelIndex + (down(pressed) ? PANEL_HOLD_STEP : -PANEL_HOLD_STEP), 0, count - 1));
    return;
  }
  const bool next = down(released);
  if (!next && !up(released)) return;
  if (!panelHoldJumped) {
    moveSheetRow(next ? ButtonNavigator::nextIndex(panelIndex, count)
                      : ButtonNavigator::previousIndex(panelIndex, count));
  }
  panelHoldJumped = false;
}

// The four Contents screens. Choosing a tab closes one and opens the next, so
// only one list is in memory at a time.
void EpubReaderActivity::openContents(const ReaderContentsTab tab, const bool returnToMenu) {
  int tocIndex = 0;
  if (tab == ReaderContentsTab::Contents) {
    RenderLock lock;
    tocIndex = currentTocIndex();
  }
  releaseSectionForChild();

  std::unique_ptr<Activity> screen;
  switch (tab) {
    case ReaderContentsTab::Contents:
      screen = makeUniqueNoThrow<EpubReaderChapterSelectionActivity>(renderer, mappedInput, epub, tocIndex);
      break;
    case ReaderContentsTab::Bookmarks:
      screen = makeUniqueNoThrow<EpubReaderBookmarksActivity>(renderer, mappedInput, epub, epub->getPath());
      break;
    case ReaderContentsTab::Clippings:
      screen = makeUniqueNoThrow<EpubReaderClippingListActivity>(renderer, mappedInput, epub->getTitle());
      break;
    case ReaderContentsTab::Footnotes:
      screen = makeUniqueNoThrow<EpubReaderFootnoteListActivity>(renderer, mappedInput, epub, currentPageFootnotes, currentSpineIndex);
      break;
  }
  if (!screen) {
    LOG_ERR("ERS", "OOM: contents tab %d", static_cast<int>(tab));
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(screen), [this, returnToMenu](const ActivityResult& result) {
    // Bookmarks and clippings can be deleted from their tabs.
    if (PRERENDER_BUILT) {
      RenderLock lock;
      pagePrerender.valid = false;
    }
    loadCachedBookmarks();
    if (const auto* next = std::get_if<ContentsTabResult>(&result.data)) {
      openContents(next->tab, returnToMenu);
      return;
    }
    if (!result.isCancelled) {
      if (const auto* chapter = std::get_if<ChapterResult>(&result.data)) {
        RenderLock lock;
        clearDeferredReposition();
        currentSpineIndex = chapter->spineIndex;
        pendingAnchor = chapter->anchor;
        nextPageNumber = 0;
        section.reset();
        requestUpdate();
        return;
      }
      if (const auto* progress = std::get_if<ProgressChangeResult>(&result.data)) {
        applyProgressChange(*progress);
        return;
      }
      if (const auto* note = std::get_if<FootnoteResult>(&result.data)) {
        navigateToHref(note->href, true);
        requestUpdate();
        return;
      }
    }
    if (returnToMenu) {
      openReaderMenu();
    } else {
      requestUpdate();
    }
  });
}
