#pragma once

#include <vector>

#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"

/**
 * The configured OPDS servers and how their downloads are saved.
 *
 * Neo reaches all of it from Apps, Online Catalogs: choosing a server browses
 * it, holding one opens a sheet to edit or delete it, and three dots
 * in the header open the sheet with the options. The other themes edit servers from Settings.
 */
class OpdsServerListActivity final : public UiListActivity {
 public:
  enum class Mode : uint8_t {
    Settings,  // edit servers, plus the two options
    Picker,    // choosing a server opens it in the OPDS browser
  };

  explicit OpdsServerListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, Mode mode = Mode::Settings);

  void onEnter() override;
  void render(RenderLock&&) override;
  bool allowsControlCenter() const override { return !optionPopup.blocksControlCenter(); }

 private:
  int listCount() const override { return static_cast<int>(rowItems_.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onRowLongPress(int index) override;
  // Popup input goes first; while it is open it consumes the pass.
  bool handleCustomInput() override;
  bool handleButtons() override;
  // Picker mode backs out to the home menu rather than finishing.
  void onBackButton() override;
  void drawChrome() override;
  const char* headerTitle() const override;

  static constexpr freeink::ui::ActionId ACTION_OPTIONS = ACTION_USER;

  const Mode mode;
  OptionPopup optionPopup;

  // Row structure (labels, actionValue; server subtitles), rebuilt only when
  // the server list itself reloads (rebuildRowItems(), called from onEnter()
  // and after returning from the server editor) — not on every repaint. The
  // folder/format rows' live subtitle is refreshed in place by buildScreen().
  std::vector<freeink::ui::ListItem> rowItems_;
  // Rows after the servers, or -1 when this mode does not list them.
  int addRow = -1;
  int folderRow = -1;
  int formatRow = -1;
  void rebuildRowItems();
  void reloadServers();
  void reloadServersLocked();  // the caller holds the render lock

  int serverRows() const;
  // Neo's Online Catalogs, where servers are also edited and deleted.
  bool managesFromPicker() const;
  bool hasOptionsButton() const;
  void editServer(int index);  // -1 adds one
  void editFolder();
  void chooseFormat();
  void openOptions();
  // Shows the options sheet again after one of its settings was edited.
  void returnToOptions();
  void showServerActions(int index);
  void confirmDelete(int index);
};
