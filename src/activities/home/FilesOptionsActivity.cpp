#include "FilesOptionsActivity.h"

#include <I18n.h>

#include <iterator>

#include "CrossPointSettings.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
struct Option {
  StrId label;
  uint8_t CrossPointSettings::* field;
};
constexpr Option OPTIONS[] = {
    {StrId::STR_SHOW_HIDDEN_FILES, &CrossPointSettings::showHiddenFiles},
    {StrId::STR_SHOW_FILE_EXTENSIONS, &CrossPointSettings::showFileExtensions},
};
}  // namespace

void FilesOptionsActivity::onEnter() {
  static_assert(std::size(OPTIONS) == ROW_COUNT);
  UiListActivity::onEnter();
  for (int i = 0; i < ROW_COUNT; ++i) {
    rows[i].label = I18N.get(OPTIONS[i].label);
    rows[i].actionValue = static_cast<int16_t>(i);
  }
}

const char* FilesOptionsActivity::headerTitle() const { return tr(STR_FILES_OPTIONS); }

void FilesOptionsActivity::buildScreen(UiScreen& screen) {
  screen.setContentMarginFromScreen(fullWidthContentMargin());
  for (int i = 0; i < ROW_COUNT; ++i) GUI.setCheckboxRow(rows[i], SETTINGS.*OPTIONS[i].field != 0);
  fui::ListProps props = makeListProps();
  props.items = rows;
  props.count = ROW_COUNT;
  props.action = ACTION_ROW;
  syncListViewport(screen, props);
  screen.list(props);
}

void FilesOptionsActivity::activateIndex(const int index) {
  nav.selected = index;
  app.clearTapFlash();
  auto& value = SETTINGS.*OPTIONS[index].field;
  value = value ? 0 : 1;
  SETTINGS.saveToFile();
  requestUpdate();
}
