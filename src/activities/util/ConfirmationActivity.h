#pragma once
#include <functional>
#include <string>

#include "activities/Activity.h"
#include "components/OptionPopup.h"

// A question with two answers. Themes with sheets draw it over the frame that
// opened it (see Activity::paintUnderSheet()), others on a screen of its own.
class ConfirmationActivity : public Activity {
 private:
  // Input data
  std::string heading;
  std::string body;
  std::string cancelLabel;
  std::string confirmLabel;
  const freeink::Icon* icon;

  OptionPopup confirmPopup;

 public:
  ConfirmationActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& heading,
                       const std::string& body, const std::string& cancelLabel = {},
                       const std::string& confirmLabel = {}, const freeink::Icon* icon = nullptr);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&& lock) override;
  bool allowsControlCenter() const override;
  // A label for sheets only: elsewhere the button keeps saying "Confirm".
  static const char* sheetLabel(const char* label);
};
