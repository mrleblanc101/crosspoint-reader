#include "OpdsServerListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstring>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "OpdsSettingsActivity.h"
#include "SettingsSection.h"
#include "activities/ActivityManager.h"
#include "activities/browser/OpdsBookBrowserActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/CatalogScreens.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/headerIcons.h"
#include "components/icons/libraryIcons.h"
#include "util/OpdsFilename.h"

namespace fui = freeink::ui;

namespace {
constexpr unsigned long SERVER_ACTIONS_HOLD_MS = 1000;

// Name shown for a server; the address stands in for a missing one.
const std::string& serverLabel(const OpdsServer& server) { return server.name.empty() ? server.url : server.name; }

// Normalizes a user-typed folder: trims spaces, "" => SD root, otherwise a
// single leading '/' and no trailing '/'. Cold path (runs once per edit).
std::string normalizeFolder(std::string v) {
  while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.erase(v.begin());
  while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
  if (v.empty()) return "";
  if (v.front() != '/') v.insert(v.begin(), '/');
  while (v.size() > 1 && v.back() == '/') v.pop_back();
  if (v == "/") return "";  // a bare slash is SD root, same as empty
  return v;
}

const char* folderText() { return SETTINGS.opdsDownloadFolder[0] ? SETTINGS.opdsDownloadFolder : tr(STR_OPDS_SD_ROOT); }

// Label shown for the current OPDS filename format in the list subtitle.
StrId opdsFormatLabel(uint8_t format) {
  switch (format) {
    case static_cast<uint8_t>(OpdsFilenameFormat::TitleAuthor):
      return StrId::STR_FMT_TITLE_AUTHOR;
    case static_cast<uint8_t>(OpdsFilenameFormat::TitleOnly):
      return StrId::STR_FMT_TITLE;
    case static_cast<uint8_t>(OpdsFilenameFormat::ServerFilename):
      return StrId::STR_FMT_SERVER_FILENAME;
    default:
      return StrId::STR_FMT_AUTHOR_TITLE;
  }
}
}  // namespace

OpdsServerListActivity::OpdsServerListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const Mode mode)
    : UiListActivity("OpdsServerList", renderer, mappedInput,
                     /*wantsTouchLongPress=*/mode == Mode::Picker && neoSettingsGroups()),
      mode(mode) {}

int OpdsServerListActivity::serverRows() const { return static_cast<int>(OPDS_STORE.getCount()); }

bool OpdsServerListActivity::managesFromPicker() const { return mode == Mode::Picker && neoSettingsGroups(); }

bool OpdsServerListActivity::hasOptionsButton() const { return mode == Mode::Picker && optionsInHeader(); }

void OpdsServerListActivity::onEnter() {
  UiListActivity::onEnter();
  app.on(
      ACTION_OPTIONS,
      [](const fui::ActionEvent&, void* user) { static_cast<OpdsServerListActivity*>(user)->openOptions(); }, this);

  // Reload from disk in case servers were added/removed by a subactivity or the web UI
  OPDS_STORE.loadFromFile();
  nav.selected = 0;
  rebuildRowItems();
}

// Rebuilds rowItems_ (labels/actionValue, server subtitles) from OPDS_STORE.
// Structural — call only when the server list actually reloads, not from
// buildScreen(). The folder/format rows' live subtitle is refreshed in place
// by buildScreen() every render instead, since those track live SETTINGS
// values that can change without a server-list reload.
void OpdsServerListActivity::rebuildRowItems() {
  rowItems_.clear();
  addRow = folderRow = formatRow = -1;
  const int serverCount = serverRows();
  rowItems_.reserve(serverCount + 3);

  const auto append = [this](const char* label) {
    fui::ListItem item;
    item.label = label;
    item.actionValue = static_cast<int16_t>(rowItems_.size());
    rowItems_.push_back(item);
    return static_cast<int>(rowItems_.size()) - 1;
  };
  const auto& servers = OPDS_STORE.getServers();
  for (int i = 0; i < serverCount; i++) {
    fui::ListItem& item = rowItems_[append(serverLabel(servers[i]).c_str())];
    if (!servers[i].name.empty()) item.subtitle = servers[i].url.c_str();
    if (managesFromPicker()) {
      item.icon = fui::bitmapFromIcon(icon_library_server_26);
      GUI.setNavigationRow(item);
    }
  }
  addRow = append(tr(STR_ADD_SERVER));
  // Neo's picker lists the options itself when it has no button for them.
  if (mode != Mode::Picker || (managesFromPicker() && !hasOptionsButton())) {
    folderRow = append(tr(STR_OPDS_DOWNLOAD_FOLDER));
    formatRow = append(tr(STR_OPDS_FILENAME_FORMAT));
  }
}

void OpdsServerListActivity::reloadServers() {
  // The rows point into the store, and the render task reads them.
  RenderLock lock(*this);
  reloadServersLocked();
}

void OpdsServerListActivity::reloadServersLocked() {
  OPDS_STORE.loadFromFile();
  rebuildRowItems();
  if (mode == Mode::Settings) nav.selected = 0;
  if (nav.selected >= listCount()) nav.selected = listCount() - 1;
  nav.follow(listCount());
}

bool OpdsServerListActivity::handleCustomInput() {
  return optionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
}

bool OpdsServerListActivity::handleButtons() {
  if (managesFromPicker() && nav.selected < serverRows() &&
      mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, SERVER_ACTIONS_HOLD_MS)) {
    showServerActions(nav.selected);
    return true;
  }
  return UiListActivity::handleButtons();
}

void OpdsServerListActivity::onBackButton() {
  if (mode == Mode::Picker) {
    activityManager.goBack();
  } else {
    finish();
  }
}

const char* OpdsServerListActivity::headerTitle() const {
  return managesFromPicker() ? tr(STR_ONLINE_CATALOGS) : tr(STR_OPDS_SERVERS);
}

void OpdsServerListActivity::drawChrome() {
  // buildScreen() draws the header that has a button.
  if (!hasOptionsButton()) UiListActivity::drawChrome();
}

void OpdsServerListActivity::activateIndex(const int index) {
  nav.selected = index;
  // Activation opens an editor/browser or repaints a new value; a lingering
  // flash would gray an unrelated row.
  app.clearTapFlash();
  if (index == folderRow) {
    editFolder();
  } else if (index == formatRow) {
    chooseFormat();
  } else if (index == addRow) {
    editServer(-1);
  } else if (mode == Mode::Picker) {
    if (const auto* server = OPDS_STORE.getServer(static_cast<size_t>(index))) activityManager.goToCatalog(*server);
  } else {
    editServer(index);
  }
  requestUpdate();
}

void OpdsServerListActivity::onRowLongPress(const int index) {
  app.clearTapFlash();
  if (managesFromPicker() && index < serverRows()) {
    showServerActions(index);
  } else {
    activateIndex(index);
  }
}

void OpdsServerListActivity::editServer(const int index) {
  auto editor = makeUniqueNoThrow<OpdsSettingsActivity>(renderer, mappedInput, index, managesFromPicker());
  if (!editor) {
    LOG_ERR("OPS", "OOM: OPDS settings activity");
    return;
  }
  startActivityForResult(std::move(editor), [this](const ActivityResult&) { reloadServers(); });
}

void OpdsServerListActivity::editFolder() {
  auto folderHandler = [this](const ActivityResult& result) {
    if (!result.isCancelled) {
      const auto& kb = std::get<KeyboardResult>(result.data);
      const std::string norm = normalizeFolder(kb.text);
      strncpy(SETTINGS.opdsDownloadFolder, norm.c_str(), sizeof(SETTINGS.opdsDownloadFolder) - 1);
      SETTINGS.opdsDownloadFolder[sizeof(SETTINGS.opdsDownloadFolder) - 1] = '\0';
      SETTINGS.saveToFile();
      requestUpdate();
    }
    returnToOptions();
  };
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_OPDS_DOWNLOAD_FOLDER),
                                              std::string(SETTINGS.opdsDownloadFolder), 63, InputType::Text),
      folderHandler);
}

// Picker like every other multi-option setting.
void OpdsServerListActivity::chooseFormat() {
  static constexpr StrId formatLabels[] = {StrId::STR_FMT_AUTHOR_TITLE, StrId::STR_FMT_TITLE_AUTHOR,
                                           StrId::STR_FMT_TITLE, StrId::STR_FMT_SERVER_FILENAME};
  // The options sheet may still be drawing: keep the render task out.
  RenderLock lock(*this);
  optionPopup.show(StrId::STR_OPDS_FILENAME_FORMAT, formatLabels, static_cast<int>(OpdsFilenameFormat::Count),
                   SETTINGS.opdsFilenameFormat, [this](int idx) {
                     SETTINGS.opdsFilenameFormat = static_cast<uint8_t>(idx);
                     SETTINGS.saveToFile();
                     returnToOptions();
                   });
  lock.unlock();
  requestUpdate();
}

void OpdsServerListActivity::openOptions() {
  if (optionPopup.isActive()) return;
  app.clearTapFlash();
  static constexpr StrId labels[] = {StrId::STR_OPDS_DOWNLOAD_FOLDER, StrId::STR_OPDS_FILENAME_FORMAT};
  RenderLock lock(*this);
  optionPopup.show(StrId::STR_CATALOG_OPTIONS, labels, 2, OptionPopup::NO_CURRENT_OPTION, [this](const int choice) {
    if (choice == 0) {
      editFolder();
    } else {
      chooseFormat();
    }
  });
  optionPopup.setValues({folderText(), I18N.get(opdsFormatLabel(SETTINGS.opdsFilenameFormat))});
  lock.unlock();
  requestUpdate();
}

void OpdsServerListActivity::returnToOptions() {
  if (!hasOptionsButton()) return;
  paintUnderSheet();
  openOptions();
}

void OpdsServerListActivity::showServerActions(const int index) {
  const auto* server = OPDS_STORE.getServer(static_cast<size_t>(index));
  if (!server || optionPopup.isActive()) return;
  nav.selected = index;
  const char* labels[] = {tr(STR_EDIT), tr(STR_DELETE)};
  static const freeink::Icon* const icons[] = {&icon_library_edit_26, &icon_library_delete_26};
  RenderLock lock(*this);
  optionPopup.show(serverLabel(*server).c_str(), server->name.empty() ? "" : server->url.c_str(), labels, 2,
                   OptionPopup::NO_CURRENT_OPTION, [this, index](const int choice) {
                     if (choice == 0) {
                       editServer(index);
                     } else {
                       confirmDelete(index);
                     }
                   });
  optionPopup.setIcons(icons);
  lock.unlock();
  requestUpdate();
}

void OpdsServerListActivity::confirmDelete(const int index) {
  const auto* server = OPDS_STORE.getServer(static_cast<size_t>(index));
  if (!server) return;
  const std::string& name = serverLabel(*server);
  std::string body = tr(STR_DELETE_SERVER_BODY);
  if (const size_t at = body.find("%s"); at != std::string::npos) body.replace(at, 2, name);

  paintUnderSheet();
  const char* const accept = ConfirmationActivity::sheetLabel(tr(STR_DELETE));
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE_SERVER_CONFIRM),
                                                              body, tr(STR_CANCEL), accept, &icon_library_delete_26);
  if (!confirmation) {
    LOG_ERR("OPS", "OOM: delete confirmation");
    return;
  }
  startActivityForResult(std::move(confirmation), [this, index](const ActivityResult& result) {
    if (result.isCancelled) return;
    bool removed;
    {
      // The rows point into the store: keep the render task out until they are rebuilt.
      RenderLock lock(*this);
      removed = OPDS_STORE.removeServer(static_cast<size_t>(index));
      reloadServersLocked();
    }
    if (!removed) {
      LOG_ERR("OPS", "Failed to remove OPDS server at index %d", index);
      paintUnderSheet();
      const char* const options[] = {tr(STR_OK_BUTTON)};
      RenderLock lock(*this);
      optionPopup.showMessage(tr(STR_DELETE_SERVER), tr(STR_ERROR_GENERAL_FAILURE), options, 1, 0, [](int) {});
    }
    requestUpdate();
  });
}

void OpdsServerListActivity::buildScreen(UiScreen& screen) {
  if (hasOptionsButton()) {
    catalogScreenHeader(screen, renderer, headerTitle(),
                        CatalogHeaderButton{fui::bitmapFromIcon(icon_header_more_32), ACTION_OPTIONS});
  }
  screen.setContentMarginFromScreen(safeAreaContentMargin(renderer));

  // rowItems_ (labels/actionValue, server subtitles) was built by
  // rebuildRowItems() when the server list last reloaded; only the
  // folder/format rows' live subtitle needs refreshing here (pointer
  // reassignment onto already-owned strings — no allocation).
  if (folderRow >= 0) {
    rowItems_[folderRow].subtitle = folderText();
    rowItems_[formatRow].subtitle = I18N.get(opdsFormatLabel(SETTINGS.opdsFilenameFormat));
  }

  fui::ListProps props = makeListProps();
  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowItems_.size());
  props.action = ACTION_ROW;
  if (managesFromPicker()) props.inputMask = fui::InputTouch | fui::InputLongPress;
  syncListViewport(screen, props);
  screen.list(props);
}

void OpdsServerListActivity::render(RenderLock&& lock) {
  if (optionPopup.processRender(renderer, mappedInput)) return;

  // Header via GUI.drawHeader (already FreeInkUI-themed) for the battery
  // indicator; the rest of the screen renders through the base skeleton.
  UiListActivity::render(std::move(lock));
}
