#include "DictionariesActivity.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FontCacheManager.h>
#include <FreeInkUIIcon.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "activities/network/TransferUi.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/CatalogScreens.h"
#include "components/MessagePage.h"
#include "components/icons/readerSheetIcons.h"
#include "util/DictionaryRegistry.h"
#include "util/StringUtils.h"

namespace fui = freeink::ui;

namespace {
// The list of the Dictionaries plugin: StarDict files made from Wiktionary.
constexpr char DOWNLOADS_URL[] =
    "https://raw.githubusercontent.com/jadehawk/dictionaries.crosspoint-plugin/refs/heads/main/"
    "dictionaries.crosspoint-plugin/catalog/index.json";
constexpr size_t MAX_LIST_BYTES = 16 * 1024;
constexpr size_t MAX_DOWNLOADS = 64;
constexpr size_t MAX_FILES = 6;
constexpr char ROOT[] = "/dictionaries";
// The registry skips dot folders, so a download cut short is never offered.
constexpr char STAGING[] = "/dictionaries/.download";
constexpr char DELETED[] = ".deleted";

bool sameName(const std::string& a, const std::string& b) {
  return StringUtils::asciiCaseCmp(a.c_str(), b.c_str()) == 0;
}

// A name from the list that can be one file or folder on a FAT card.
bool isSafeName(const std::string& name) {
  return !name.empty() && name.size() < DictionaryRegistry::MAX_NAME_BYTES && name.front() != '.' &&
         name.back() != '.' && name.back() != ' ' && name.find_first_of("/\\:*?\"<>|") == std::string::npos &&
         std::none_of(name.begin(), name.end(), [](const char c) { return static_cast<unsigned char>(c) < 0x20; });
}

// Settings lists dictionaries by folder, so a new one gets the readable name. A
// folder of that name that holds no usable dictionary is left alone.
std::string freeFolderName(const std::string& title, const std::string& id) {
  const std::string& name = isSafeName(title) ? title : id;
  std::string candidate = name;
  for (int number = 2; Storage.exists((std::string(ROOT) + "/" + candidate).c_str()); ++number) {
    if (number > 9) return {};
    candidate = name + " " + std::to_string(number);
  }
  return candidate;
}

std::string sizeText(const uint64_t bytes) {
  char text[24];
  const auto tenths = static_cast<unsigned>(bytes * 10 / (1024 * 1024));
  snprintf(text, sizeof(text), "%u.%u MB", tenths / 10, tenths % 10);
  return text;
}

std::string wordsText(const uint32_t words) {
  return words >= 10000 ? std::to_string(words / 1000) + "k" : std::to_string(words);
}

std::string withName(const char* text, const std::string& name) {
  std::string result = text;
  if (const size_t at = result.find("%s"); at != std::string::npos) result.replace(at, 2, name);
  return result;
}

uint32_t wordCount(const std::string& infoPath) {
  constexpr size_t MAX_INFO_BYTES = 8 * 1024;
  constexpr char KEY[] = "wordcount=";
  std::string info;
  if (!Storage.exists(infoPath.c_str()) || !Storage.readFileToString("DICT", infoPath, MAX_INFO_BYTES, info)) return 0;
  const size_t at = info.find(KEY);
  return at == std::string::npos ? 0 : strtoul(info.c_str() + at + strlen(KEY), nullptr, 10);
}

uint64_t folderBytes(const std::string& path) {
  auto dir = Storage.open(path.c_str());
  if (!dir || !dir.isDirectory()) return 0;
  uint64_t bytes = 0;
  for (auto entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    if (!entry.isDirectory()) bytes += entry.fileSize64();
  }
  return bytes;
}
}  // namespace

DictionariesActivity::DictionariesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : CatalogActivity("Dictionaries", renderer, mappedInput) {}

void DictionariesActivity::onEnter() {
  CatalogActivity::onEnter();
  showPage(Page::Installed);
}

void DictionariesActivity::loadInstalled() {
  installed.clear();
  std::vector<DictionaryEntry> found;
  DictionaryRegistry::discover(found);
  installed.reserve(found.size());
  for (const auto& entry : found) {
    // A folder of the same name in the hidden root is never used for lookups.
    if (!installed.empty() && installed.back().name == entry.name) continue;
    std::string base;
    if (!DictionaryRegistry::resolveBasePath(entry.name.c_str(), base)) continue;
    Installed item;
    item.name = entry.name;
    item.path = base.substr(0, base.rfind('/'));
    item.words = wordCount(base + ".ifo");
    item.bytes = folderBytes(item.path);
    installed.push_back(std::move(item));
  }
}

const DictionariesActivity::Installed* DictionariesActivity::installedCopy(const Download& item) const {
  // The plugin names the folder after the id.
  const auto it = std::find_if(installed.begin(), installed.end(), [&item](const Installed& copy) {
    return sameName(copy.name, item.title) || sameName(copy.name, item.id);
  });
  return it == installed.end() ? nullptr : &*it;
}

void DictionariesActivity::showPage(const Page next) {
  {
    RenderLock lock(*this);
    loadInstalled();
    if (page != next) {
      nav.reset();
      if (next == Page::UseYourOwn) openedFrom = page;
    }
    page = next;
    state = State::BROWSING;
    rebuildRows();
    if (nav.selected >= listCount()) nav.selected = std::max(0, listCount() - 1);
  }
  requestUpdate();
}

void DictionariesActivity::rebuildRows() {
  rows.clear();
  rowTexts.clear();
  if (page == Page::UseYourOwn || showsEmptyPage()) return;
  const size_t count = (page == Page::Installed ? installed.size() : downloads.size()) + 1;
  rows.reserve(count);
  rowTexts.reserve(count);  // the rows point into it
  const auto addRow = [this](const char* label, std::string words, std::string value) {
    rowTexts.push_back({words.empty() ? std::string() : withName(tr(STR_DICT_ENTRIES), words), std::move(value)});
    fui::ListItem row;
    row.label = label;
    if (!rowTexts.back().subtitle.empty()) row.subtitle = rowTexts.back().subtitle.c_str();
    if (!rowTexts.back().value.empty()) row.value = rowTexts.back().value.c_str();
    row.actionValue = static_cast<int16_t>(rows.size());
    rows.push_back(row);
  };
  if (page == Page::Installed) {
    for (const auto& item : installed) {
      addRow(item.name.c_str(), item.words ? wordsText(item.words) : std::string(), sizeText(item.bytes));
    }
    addRow(tr(STR_DICT_GET_MORE), {}, {});
  } else {
    for (const auto& item : downloads) {
      addRow(item.title.c_str(), item.words, installedCopy(item) ? tr(STR_INSTALLED) : sizeText(item.bytes));
    }
    addRow(tr(STR_DICT_OWN), {}, {});
    rows.back().subtitle = tr(STR_DICT_OWN_DESC);
  }
  GUI.setNavigationRow(rows.back());
}

bool DictionariesActivity::showsEmptyPage() const {
  return state == State::BROWSING && page == Page::Installed && installed.empty();
}

void DictionariesActivity::buildScreen(UiScreen& screen) {
  const char* title = tr(STR_DICTIONARIES);
  if (page == Page::Get && state != State::DOWNLOADING && state != State::DONE) title = tr(STR_DICT_GET);
  if (page == Page::UseYourOwn) title = tr(STR_DICT_OWN);
  screenHeader(screen, title);
  if (buildStatusScreen(screen, /*boldError=*/false)) return;

  MessagePage message;
  if (state == State::DONE) {
    const char* use = mappedInput.hasTouch() ? tr(STR_DICT_INSTALLED_DESC) : tr(STR_DICT_INSTALLED_MENU);
    message = {.icon = MessageIcon::Done,
               .heading = tr(STR_DICT_INSTALLED),
               .body = newOneSelected ? use : tr(STR_DICT_INSTALLED_CHOOSE),
               .action = tr(STR_DONE)};
  } else if (showsEmptyPage()) {
    message = {.icon = MessageIcon::Library,
               .heading = tr(STR_DICT_NONE),
               .body = tr(STR_DICT_NONE_DESC),
               .action = tr(STR_DICT_GET),
               .secondary = tr(STR_DICT_OWN)};
  }
  if (message.heading) {
    if (!drawMessagePage(renderer, message)) catalogCenteredBlock(screen, {{message.heading, true}, {message.body}});
    return;
  }
  if (page == Page::UseYourOwn) {
    static constexpr StrId STEPS[] = {StrId::STR_DICT_OWN_STEP_1, StrId::STR_DICT_OWN_STEP_2,
                                      StrId::STR_DICT_OWN_STEP_3, StrId::STR_DICT_OWN_STEP_4};
    transfer_ui::drawSteps(renderer, STEPS, std::size(STEPS));
    return;
  }

  fui::ListProps props = makeListProps();
  props.items = rows.data();
  props.count = static_cast<uint16_t>(rows.size());
  props.action = ACTION_ROW;
  props.valueInset = 8;  // air between the size and the row edge
  syncListViewport(screen, props);
  screen.list(props);
}

void DictionariesActivity::drawFooter() {
  const char* back = tr(STR_BACK);
  const char* confirm = "";
  const char* up = "";
  const char* down = "";
  if (state == State::DOWNLOADING) {
    back = tr(STR_CANCEL);
  } else if (state == State::ERROR) {
    confirm = tr(STR_RETRY);
  } else if (state == State::DONE) {
    confirm = tr(STR_DONE);
  } else if (showsEmptyPage()) {
    confirm = tr(STR_SELECT);
    down = tr(STR_DICT_OWN);
  } else if (state == State::BROWSING && page != Page::UseYourOwn) {
    confirm = tr(STR_SELECT);
    up = tr(STR_DIR_UP);
    down = tr(STR_DIR_DOWN);
  }
  const auto labels = mappedInput.mapLabels(back, confirm, up, down);
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

bool DictionariesActivity::handleCustomInput() {
  const bool message = state == State::DONE || showsEmptyPage();
  if (!message && !(state == State::BROWSING && page == Page::UseYourOwn)) return CatalogActivity::handleCustomInput();

  // Back first: a header back tap is also a screen tap.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onBackButton();
    return true;
  }
  if (!message) return true;
  const bool confirmed = mappedInput.wasReleased(MappedInputManager::Button::Confirm);
  int x = 0;
  int y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y);
  if (state == State::DONE) {
    if (confirmed || tapped) showPage(Page::Installed);
    return true;
  }
  const MessageButton button = tapped ? messagePageButtonAt(renderer, x, y) : MessageButton::None;
  if (confirmed || button == MessageButton::Action) {
    openDownloads();
  } else if (button == MessageButton::Secondary || mappedInput.wasReleased(MappedInputManager::Button::NavNext)) {
    showPage(Page::UseYourOwn);
  }
  return true;
}

void DictionariesActivity::onBackButton() {
  if (state == State::BROWSING && page == Page::Installed) {
    finish();
    return;
  }
  if (page == Page::UseYourOwn) {
    showPage(openedFrom);
  } else {
    showPage(state == State::ERROR && !downloads.empty() ? Page::Get : Page::Installed);
  }
}

void DictionariesActivity::activateIndex(const int index) {
  nav.selected = index;
  app.clearTapFlash();
  if (page == Page::Installed) {
    if (index < static_cast<int>(installed.size())) {
      confirmDelete(installed[index]);
    } else {
      openDownloads();
    }
    return;
  }
  if (index >= static_cast<int>(downloads.size())) {
    showPage(Page::UseYourOwn);
  } else if (const Installed* copy = installedCopy(downloads[index])) {
    confirmDelete(*copy);
  } else {
    download(index);
  }
}

void DictionariesActivity::openDownloads() {
  if (!downloads.empty()) {
    showPage(Page::Get);
    return;
  }
  {
    RenderLock lock(*this);
    page = Page::Get;
    nav.reset();
    rows.clear();
    downloading = -1;
    statusMessage = tr(STR_CHECKING_WIFI);
    state = State::CHECK_WIFI;
  }
  requestUpdate();
  checkAndConnectWifi();
}

void DictionariesActivity::startBrowse() {
  if (downloading >= 0) {  // Wi-Fi is back after a download that failed
    download(downloading);
    return;
  }
  beginLoading();
  if (fetchDownloads()) showPage(Page::Get);
}

void DictionariesActivity::retryBrowse() { startBrowse(); }

bool DictionariesActivity::fetchDownloads() {
  // One block, taken before the connection takes its own.
  if (auto* fonts = renderer.getFontCacheManager()) {
    RenderLock lock(*this);
    fonts->releaseSdFontCaches();
  }
  if (ESP.getFreeHeap() < HttpDownloader::MIN_TLS_FREE_HEAP + MAX_LIST_BYTES ||
      ESP.getMaxAllocHeap() < HttpDownloader::MIN_TLS_MAX_ALLOC + MAX_LIST_BYTES) {
    LOG_ERR("DICT", "Low heap for the list (%u free)", ESP.getFreeHeap());
    fail(StrId::STR_MEMORY_ERROR);
    return false;
  }
  std::string body;
  body.reserve(MAX_LIST_BYTES);
  const bool fetched = HttpDownloader::fetchUrl(DOWNLOADS_URL, [&body](const uint8_t* data, const size_t length) {
    if (body.size() + length > MAX_LIST_BYTES) return false;
    body.append(reinterpret_cast<const char*>(data), length);
    return true;
  });
  if (!fetched) {
    LOG_ERR("DICT", "List fetch failed: %d", HttpDownloader::lastStatus());
    fail(HttpDownloader::lastStatus() == 0 ? StrId::STR_FEED_UNREACHABLE : StrId::STR_FEED_SERVER_ERROR);
    return false;
  }
  JsonDocument doc;
  const auto error = deserializeJson(doc, body);
  std::vector<Download> found;
  for (const JsonObjectConst item : doc["items"].as<JsonArrayConst>()) {
    if (found.size() == MAX_DOWNLOADS) break;
    Download entry;
    entry.id = item["id"] | "";
    entry.title = item["title"] | "";
    entry.base = item["base"] | "";
    entry.bytes = item["bytes"] | static_cast<uint64_t>(0);
    // "1390k entries, 58.9 MB": only the number, the rest is English.
    const std::string detail = item["author"] | "";
    if (const size_t end = detail.find(" entries"); end != std::string::npos) entry.words = detail.substr(0, end);
    for (const JsonVariantConst file : item["files"].as<JsonArrayConst>()) entry.files.push_back(file | "");
    const bool valid = isSafeName(entry.id) && !entry.title.empty() && entry.base.starts_with("https://") &&
                       !entry.files.empty() && entry.files.size() <= MAX_FILES &&
                       std::all_of(entry.files.begin(), entry.files.end(), isSafeName);
    if (valid) found.push_back(std::move(entry));
  }
  if (error || found.empty()) {
    LOG_ERR("DICT", "List not usable: %s", error.c_str());
    fail(StrId::STR_PARSE_FEED_FAILED);
    return false;
  }
  RenderLock lock(*this);
  downloads = std::move(found);
  return true;
}

void DictionariesActivity::download(const int index) {
  downloading = index;
  const Download& item = downloads[index];
  beginDownload(item.title);
  const auto result = downloadFiles(item);
  if (result != HttpDownloader::OK && Storage.exists(STAGING)) Storage.removeDir(STAGING);
  finishDownload(result, lastDownloadStatus ? "HTTP " + std::to_string(lastDownloadStatus) : std::string());
}

HttpDownloader::DownloadError DictionariesActivity::downloadFiles(const Download& item) {
  const std::string folder = freeFolderName(item.title, item.id);
  const std::string target = std::string(ROOT) + "/" + folder;
  if (Storage.exists(STAGING)) Storage.removeDir(STAGING);
  if (folder.empty() || !Storage.ensureDirectoryExists(ROOT) || !Storage.mkdir(STAGING)) {
    LOG_ERR("DICT", "Cannot prepare %s", target.c_str());
    return HttpDownloader::FILE_ERROR;
  }
  const size_t count = item.files.size();
  for (size_t i = 0; i < count; ++i) {
    if (count > 1) {
      RenderLock lock(*this);
      statusMessage = item.title + " (" + std::to_string(i + 1) + "/" + std::to_string(count) + ")";
    }
    const auto result = downloadFile(item.base + item.files[i], std::string(STAGING) + "/" + item.files[i]);
    if (result != HttpDownloader::OK) return result;
  }
  if (!Storage.rename(STAGING, target.c_str())) {
    LOG_ERR("DICT", "Cannot rename to %s", target.c_str());
    return HttpDownloader::FILE_ERROR;
  }
  // The first one works at once; a choice made in Settings stays.
  std::string base;
  newOneSelected = !DictionaryRegistry::resolveBasePath(SETTINGS.dictionaryName, base);
  if (newOneSelected) {
    snprintf(SETTINGS.dictionaryName, sizeof(SETTINGS.dictionaryName), "%s", folder.c_str());
    SETTINGS.saveToFile();
  }
  return HttpDownloader::OK;
}

void DictionariesActivity::downloadFinished(const bool cancelled) {
  if (cancelled) {
    downloading = -1;
    showPage(Page::Get);
    return;
  }
  {
    RenderLock lock(*this);
    downloading = -1;
    page = Page::Installed;
    nav.reset();
    rows.clear();
    state = State::DONE;
  }
  requestUpdate();
}

void DictionariesActivity::confirmDelete(const Installed& item) {
  const std::string body = withName(tr(STR_DICT_DELETE_BODY), item.name);
  paintUnderSheet();
  const char* const accept = ConfirmationActivity::sheetLabel(tr(STR_DELETE));
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_DICT_DELETE_CONFIRM), body,
                                                              tr(STR_CANCEL), accept, &icon_sheet_delete_28);
  if (!confirmation) {
    LOG_ERR("DICT", "OOM: delete confirmation");
    return;
  }
  startActivityForResult(std::move(confirmation), [this, name = item.name, path = item.path](const ActivityResult& r) {
    if (r.isCancelled) return;
    // Hidden first: a delete cut short must not leave half a dictionary behind.
    const std::string hidden = path.substr(0, path.rfind('/') + 1) + DELETED;
    if (Storage.exists(hidden.c_str())) Storage.removeDir(hidden.c_str());
    if (!Storage.rename(path.c_str(), hidden.c_str())) {
      LOG_ERR("DICT", "Cannot delete %s", path.c_str());
    } else if (name == SETTINGS.dictionaryName) {
      SETTINGS.dictionaryName[0] = '\0';
      SETTINGS.saveToFile();
    }
    if (Storage.exists(hidden.c_str())) Storage.removeDir(hidden.c_str());
    showPage(page);
  });
}
