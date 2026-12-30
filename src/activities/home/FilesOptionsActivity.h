#pragma once

#include "activities/UiListActivity.h"

// Neo: which files the file browser lists and how, opened from the gear in its
// header. The other themes have the same two settings under System.
class FilesOptionsActivity final : public UiListActivity {
 public:
  FilesOptionsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("FilesOptions", renderer, mappedInput) {}
  void onEnter() override;

 private:
  static constexpr int ROW_COUNT = 2;
  freeink::ui::ListItem rows[ROW_COUNT]{};

  int listCount() const override { return ROW_COUNT; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
};
