#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Neo: a 44 px status bar over a 56 px title bar, rows with dotted rules, a
// solid ink selection and a page footer. NeoHomeUi draws its Home screen.
namespace NeoMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  // The band starts at 10 and ends at 100: status bar to 44, title bar below.
  v.topPadding = 10;
  v.batteryWidth = 28;  // drawStatusBar() adds 2: the 30 px box of drawRoundBattery()
  v.batteryBarHeight = 34;
  v.headerHeight = 90;
  v.headerUnderlineSize = 0;
  v.verticalSpacing = 10;
  v.listRowHeight = 58;
  v.listRowRadius = 12;
  v.listInset = 12;
  v.listSidePadding = 16;
  v.listTouchSidePadding = v.contentSidePadding - v.listInset;  // rows start under the back arrow
  v.listSelectionStyle = 0;                                     // invert fill
  v.popupTopOffsetRatio = 0.46f;
  v.popupMarginX = 28;
  v.popupMarginY = 18;
  v.popupFrameThickness = 4;
  v.popupCornerRadius = 16;
  v.optionPopupItemSpacing = 4;
  v.optionPopupInnerPadding = 24;
  v.optionPopupSelectionVPadding = 14;
  v.controlRadius = 12;
  v.sheetRadius = 0;
  v.capsuleRadius = 12;
  v.accentFonts = true;
  v.statusIcons = true;
  v.listCompactText = true;
  v.listSeparators = true;
  v.listChevrons = true;
  v.listSwitches = true;
  v.outlinedButtons = true;
  v.optionSheet = true;
  v.messagePages = true;
  v.tabPills = true;
  v.libraryCovers = true;
  v.readerSheets = true;
  v.controlSheet = true;
  v.pageFooterHeight = 56;
  return v;
}();
}  // namespace NeoMetrics

class NeoTheme : public LyraTheme {
 public:
  void drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                       const char* btn4) const override;
  Rect popupRect(const GfxRenderer& renderer, const char* message, PopupIcon icon) const override;
  Rect drawPopup(const GfxRenderer& renderer, const char* message, PopupIcon icon) const override;
  void fillPopupProgress(const GfxRenderer& renderer, const Rect& layout, int progress) const override;
};
