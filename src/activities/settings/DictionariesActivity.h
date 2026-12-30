#pragma once

#include <string>
#include <vector>

#include "activities/CatalogActivity.h"

// Apps > Manage > Dictionaries: the dictionaries on the SD card, the ones that
// can be downloaded, and how to copy one by hand. The reader looks words up in
// the one chosen in Settings, Reader.
class DictionariesActivity final : public CatalogActivity {
 public:
  DictionariesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;

 private:
  enum class Page : uint8_t { Installed, Get, UseYourOwn };

  struct Installed {
    std::string name;  // folder name, as listed in Settings
    std::string path;  // folder path
    uint32_t words = 0;
    uint64_t bytes = 0;
  };
  struct Download {
    std::string id;
    std::string title;
    std::string words;  // "1390k"
    std::string base;
    std::vector<std::string> files;
    uint64_t bytes = 0;
  };
  struct RowText {
    std::string subtitle;
    std::string value;
  };

  int listCount() const override { return static_cast<int>(rows.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  bool handleCustomInput() override;
  void onBackButton() override;
  // The header belongs to the screen, as in the other catalogs.
  void drawChrome() override {}
  void drawFooter() override;

  void startBrowse() override;
  void retryBrowse() override;
  bool hasSearch() const override { return false; }
  void performSearch(const std::string&) override {}
  void downloadFinished(bool cancelled) override;
  void wifiSelectionCancelled() override { showPage(Page::Installed); }

  void showPage(Page next);
  void openDownloads();
  bool showsEmptyPage() const;
  void loadInstalled();
  void rebuildRows();
  bool fetchDownloads();
  const Installed* installedCopy(const Download& item) const;
  void download(int index);
  HttpDownloader::DownloadError downloadFiles(const Download& item);
  void confirmDelete(const Installed& item);

  Page page = Page::Installed;
  std::vector<Installed> installed;
  std::vector<Download> downloads;
  bool newOneSelected = false;        // whether lookups use the dictionary just installed
  Page openedFrom = Page::Installed;  // the page UseYourOwn goes back to
  int downloading = -1;               // index of the last download started, for Retry
  // Rows of the open page; rowTexts holds what their items point to.
  std::vector<freeink::ui::ListItem> rows;
  std::vector<RowText> rowTexts;
};
