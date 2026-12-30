#pragma once

#include <I18n.h>

#include <string>
#include <vector>

#include "MappedInputManager.h"
#include "activities/Activity.h"

class BmpViewerActivity final : public Activity {
 public:
  // Runs its own grayscale passes over a full-screen image.
  bool wantsGrayFrame() const override { return false; }
  // Paints outside render(), so it could not restore the picture under the panel.
  bool allowsControlCenter() const override;
  BmpViewerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string filePath);

  void onEnter() override;
  void onExit() override;
  void loop() override;

 private:
  void loadSiblingImages();
  void doSetSleepCover();
  bool canSetSleepCover() const;
  bool renderImage();
  void showImage(bool withProgress);
  void showFailure(StrId message);
  // The bars above and below the picture, on touch boards with themes that have them.
  bool usesBars() const;
  void drawBars() const;
  bool handleBarTap(int x, int y);
  bool openSibling(int delta);
  void confirmSleepCover();
  bool saveJpegSleepCover();

  std::string filePath;
  std::vector<std::string> siblingImages;
  int currentImageIndex = -1;
  bool barsShown = false;
  bool failed = false;
};
