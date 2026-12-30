#include "SettingsListActivity.h"

#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "SettingsActivity.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/settingsIcons.h"

namespace fui = freeink::ui;

namespace {
constexpr int16_t ICON_SIZE = 32;

const freeink::Icon& sectionIcon(const SettingsSection section) {
  switch (section) {
    case SettingsSection::Display:
      return neoSettingsGroups() ? icon_settings_appearance_32 : icon_smartphone_32;
    case SettingsSection::Sleep:
      return icon_settings_sleep_32;
    case SettingsSection::Reader:
      return icon_book_open_32;
    case SettingsSection::Controls:
      return icon_pointer_32;
    case SettingsSection::Library:
      return icon_library_32;
    case SettingsSection::Network:
      return icon_wifi_32;
    case SettingsSection::General:
    case SettingsSection::End:
      break;
  }
  return icon_settings_32;
}
}  // namespace

SettingsListActivity::SettingsListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SettingsSection openSection)
    : UiListActivity("SettingsList", renderer, mappedInput), pendingSection(openSection) {}

void SettingsListActivity::onEnter() {
  UiListActivity::onEnter();
  rebuildRows();
}

void SettingsListActivity::onExit() {
  UiListActivity::onExit();
  UITheme::getInstance().reload();  // Re-apply theme in case it was changed
}

void SettingsListActivity::loop() {
  if (pendingSection != SettingsSection::End) {
    const SettingsSection section = pendingSection;
    pendingSection = SettingsSection::End;
    openSection(section);
    return;
  }
  UiListActivity::loop();
}

// Rebuilds the rows; call when entering and after a section returns (the UI
// language or the theme, and with it the groups, may have changed).
void SettingsListActivity::rebuildRows() {
  const bool neo = neoSettingsGroups();
  int row = 0;
  for (size_t i = 0; i < SETTINGS_SECTION_COUNT; ++i) {
    const auto section = static_cast<SettingsSection>(i);
    if (section == SettingsSection::Sleep && !neo) continue;
    rowSections_[row] = section;
    auto& item = rowItems_[row++];
    item = fui::ListItem{};
    item.label = I18N.get(settingsSectionTitle(section));
    item.icon = fui::bitmapFromIcon(sectionIcon(section));
    item.actionValue = static_cast<int16_t>(row - 1);
    if (!neo) GUI.setNavigationRow(item);
  }
  rowCount_ = row;
}

int SettingsListActivity::rowOf(const SettingsSection section) const {
  const auto end = rowSections_.begin() + rowCount_;
  const auto row = std::find(rowSections_.begin(), end, section);
  return row == end ? 0 : static_cast<int>(row - rowSections_.begin());
}

void SettingsListActivity::buildScreen(UiScreen& screen) {
  screen.setContentMarginFromScreen(fullWidthContentMargin());

  fui::ListProps props = makeListProps();
  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowCount_);
  props.action = ACTION_ROW;
  // Rows are as tall as a label plus a small second line, giving the icons air.
  const auto& theme = screen.theme();
  const int16_t textHeight = static_cast<int16_t>(screen.target().lineHeight(theme.bodyText.font) +
                                                  screen.target().lineHeight(theme.smallText.font));
  const int16_t paddingY = mappedInput.hasTouch() ? theme.listTouchRowPaddingY : theme.listRowPaddingY;
  props.rowHeight = static_cast<int16_t>(std::max<int16_t>(textHeight, ICON_SIZE) + 2 * paddingY);
  if (neoSettingsGroups()) {
    // Large rows apart from each other, without rules or chevrons.
    constexpr int16_t ROW_HEIGHT = 68;
    props.rowHeight = ROW_HEIGHT;
    props.rowGap = 4;
    props.labelText = theme.bodyText;
    props.separatorPaint = fui::Paint::solid(fui::Color::White);  // none would mean the theme's rule
  }
  syncListViewport(screen, props);
  screen.list(props);
}

void SettingsListActivity::activateIndex(const int index) {
  // The section screen replaces this one; a lingering flash would gray an
  // unrelated element on return.
  app.clearTapFlash();
  openSection(rowSections_[index]);
}

void SettingsListActivity::openSection(const SettingsSection section) {
  nav.selected = rowOf(section);
  auto activity = makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, section);
  if (!activity) {
    LOG_ERR("SETTINGS", "OOM: SettingsActivity");
    return;
  }
  startActivityForResult(std::move(activity), [this, section](const ActivityResult&) {
    {
      RenderLock lock(*this);
      rebuildRows();
      nav.selected = rowOf(section);
    }
    // A theme change inside the section must restyle this screen too.
    resetUi();
    requestUpdate();
  });
}

void SettingsListActivity::onBackButton() { onGoHome(); }

void SettingsListActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // Version rides in the header's trailing label slot: the footer position
  // conflicts with button hints on non-touch devices.
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 tr(STR_SETTINGS_TITLE), CROSSPOINT_VERSION);
}
