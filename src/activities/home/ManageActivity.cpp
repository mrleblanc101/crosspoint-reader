#include "ManageActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include "CrossPointSettings.h"
#include "activities/settings/DictionariesActivity.h"
#include "activities/settings/FontDownloadActivity.h"
#include "components/UiAppHelpers.h"
#include "components/icons/manageIcons.h"

namespace fui = freeink::ui;

ManageActivity::ManageActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const AppsScreen returningFrom)
    : UiListActivity("Manage", renderer, mappedInput), returningFrom(returningFrom) {}

void ManageActivity::onEnter() {
  UiListActivity::onEnter();
  const auto setRow = [this](const Row index, const StrId label, const StrId subtitle, const fui::BitmapRef icon) {
    fui::ListItem& row = rows[index];
    row.label = I18N.get(label);
    row.subtitle = I18N.get(subtitle);
    row.icon = icon;
    row.actionValue = static_cast<int16_t>(index);
    GUI.setNavigationRow(row);
  };
  setRow(ROW_FILES, StrId::STR_MANAGE_FILES, StrId::STR_MANAGE_FILES_DESC, listIconFor(UIIcon::Folder, 32));
  setRow(ROW_FONTS, StrId::STR_FONTS, StrId::STR_FONTS_DESC, fui::bitmapFromIcon(icon_manage_fonts_32));
  setRow(ROW_DICTIONARIES, StrId::STR_DICTIONARIES, StrId::STR_DICTIONARIES_DESC,
         fui::bitmapFromIcon(icon_manage_dictionaries_32));
  if (returningFrom == AppsScreen::Fonts) moveSelectionTo(ROW_FONTS);
  if (returningFrom == AppsScreen::Dictionaries) moveSelectionTo(ROW_DICTIONARIES);
}

const char* ManageActivity::headerTitle() const { return tr(STR_MANAGE); }

void ManageActivity::buildScreen(UiScreen& screen) {
  screen.setContentMarginFromScreen(fullWidthContentMargin());
  fui::ListProps props = makeListProps();
  props.items = rows;
  props.count = ROW_COUNT;
  props.action = ACTION_ROW;
  props.rowHeight = 72;
  syncListViewport(screen, props);
  screen.list(props);
}

void ManageActivity::activateIndex(const int index) {
  nav.selected = index;
  app.clearTapFlash();
  if (index == ROW_FILES) {
    activityManager.openAppsScreen(AppsScreen::Files);
    return;
  }
  if (index == ROW_DICTIONARIES) {
    auto dictionaries = makeUniqueNoThrow<DictionariesActivity>(renderer, mappedInput);
    if (!dictionaries) {
      LOG_ERR("MANAGE", "OOM: dictionaries");
      return;
    }
    // As with Fonts below, leaving restarts the device when Wi-Fi was used.
    activityManager.setAppsReturnRow(AppsScreen::Dictionaries);
    startActivityForResult(std::move(dictionaries), [](const ActivityResult&) {});
    return;
  }
  auto fonts = makeUniqueNoThrow<FontDownloadActivity>(renderer, mappedInput);
  if (!fonts) {
    LOG_ERR("MANAGE", "OOM: font manager");
    return;
  }
  // Leaving Fonts restarts the device when Wi-Fi was used.
  activityManager.setAppsReturnRow(AppsScreen::Fonts);
  startActivityForResult(std::move(fonts), [](const ActivityResult&) { SETTINGS.saveToFile(); });
}
