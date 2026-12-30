#pragma once

#include "activities/UiListActivity.h"

// Apps > Manage: what is on the SD card, as files, reading fonts and dictionaries.
class ManageActivity final : public UiListActivity {
 public:
  ManageActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, AppsScreen returningFrom);

  void onEnter() override;

 private:
  enum Row : int { ROW_FILES, ROW_FONTS, ROW_DICTIONARIES, ROW_COUNT };

  int listCount() const override { return ROW_COUNT; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override { activityManager.goBack(); }

  freeink::ui::ListItem rows[ROW_COUNT]{};
  const AppsScreen returningFrom;
};
