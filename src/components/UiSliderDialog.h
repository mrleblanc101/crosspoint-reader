#pragma once
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "components/SheetStyle.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/UiAppHost.h"
#include "fontIds.h"

// Shared slider-dialog popup, drawn over the current screen (no clear) via
// fui::optionDialog with the same chrome OptionPopup uses: title caption, a
// large value readout as the headline, a full-width capsule slider with the
// range endpoints above it, and a [-] [+] [Confirm] option-button row on
// touch boards or two step-hint lines on button boards. Cancel is Back or a
// tap outside the dialog. Used by the interval and percent selection
// dialogs, which differ only in how they format the readout, endpoints, and
// hints and what the actions do.
struct UiSliderDialogSpec {
  const char* title = nullptr;    // dialog caption
  const char* readout = nullptr;  // preformatted current-value text
  int value = 0;                  // slider position (0-based within max)
  int max = 1;                    // slider range
  // Range endpoints, drawn small over the slider band's ends ("0%" / "100%").
  const char* minLabel = nullptr;
  const char* maxLabel = nullptr;
  freeink::ui::ActionId sliderAction = 0;
  freeink::ui::ActionId stepAction = 0;  // dispatched with value -1 / +1
  freeink::ui::ActionId okAction = 0;
  // Absorbs taps on the dialog body (needs no handler); the activity treats
  // an unrouted release with real coordinates as tap-outside = cancel.
  freeink::ui::ActionId chromeAction = 0;
  // Step hints for button boards (small step, large step); skipped on touch.
  const char* hintLine1 = nullptr;
  const char* hintLine2 = nullptr;
  const char* hintLine3 = nullptr;
};

// Used only by the serialized UI renderer. Share the scratch props instead of
// keeping another StyleSet resident for each popup or putting it on the stack.
inline freeink::ui::OptionDialogProps& sliderDialogChrome(const UiAppHost::UiScreen& screen, const char* title,
                                                          const char* readout) {
  namespace fui = freeink::ui;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& theme = screen.theme();
  static fui::OptionDialogProps props;
  props.title = title;
  props.headline = readout;
  props.options = nullptr;
  props.optionCount = 0;
  props.contentHeight = 0;
  props.inputMask = fui::InputTouch;
  props.titleText = theme.smallText;
  props.titleText.bold = true;
  props.titleText.align = fui::TextAlign::Center;
  props.headlineText = theme.titleText;
  props.headlineText.bold = true;
  props.headlineText.align = fui::TextAlign::Center;
  const int16_t innerPadding = static_cast<int16_t>(metrics.optionPopupInnerPadding);
  props.padding = {innerPadding, innerPadding, innerPadding, innerPadding};
  props.gap = static_cast<int16_t>(metrics.optionPopupItemSpacing);
  // Outlined buttons need air between them; an unset StyleSet keeps the SDK's defaults.
  props.buttonStyles = metrics.outlinedButtons ? theme.button : fui::StyleSet{};
  if (metrics.outlinedButtons) props.gap = std::max<int16_t>(props.gap, 8);
  props.styles = fui::defaultPopupStyles();
  props.styles.normal.border = fui::Paint::solid(fui::Color::Black);
  props.styles.normal.borderWidth = static_cast<uint8_t>(metrics.popupFrameThickness);
  props.styles.normal.radius = static_cast<uint8_t>(metrics.popupCornerRadius);
  props.styles.selected = props.styles.normal;
  props.styles.focused = props.styles.normal;
  props.styles.active = props.styles.normal;
  props.styles.disabled = props.styles.normal;
  if (metrics.optionSheet) {
    props.padding = {SHEET_CONTENT_TOP, SHEET_SIDE_PADDING, SHEET_SIDE_PADDING, SHEET_SIDE_PADDING};
    props.titleText.font = theme.bodyText.font;
    props.titleText.align = fui::TextAlign::Left;
    // drawSheetFrame() rules the top edge only.
    props.styles.normal.borderWidth = 0;
    props.styles.normal.radius = 0;
  }
  return props;
}

inline int16_t sliderDialogWidth(const freeink::ui::Rect bounds) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  if (metrics.optionSheet) return bounds.width;
  return freeink::ui::clampI16(
      std::min<int>(bounds.width * 3 / 4, bounds.width - metrics.optionPopupDialogSideMargin * 2));
}

// Draws the panel at the bottom edge or in the middle of `bounds`, as the theme
// has it, and returns its content band.
inline freeink::ui::Rect drawSliderDialog(UiAppHost::UiScreen& screen, const GfxRenderer& renderer,
                                          const freeink::ui::Rect bounds, const int16_t height,
                                          const freeink::ui::OptionDialogProps& props,
                                          const freeink::ui::ActionId chromeAction) {
  namespace fui = freeink::ui;
  const bool sheet = UITheme::getInstance().getMetrics().optionSheet;
  const int16_t width = sliderDialogWidth(bounds);
  const fui::Rect dialog = sheet ? fui::makeRect(bounds.x, bounds.bottom() - height, width, height)
                                 : fui::centeredRect(bounds, fui::Size{width, height});
  if (sheet) drawSheetScrim(renderer, dialog.y);
  // Chrome guard first, controls after: routing scans newest-first, so the
  // buttons and slider win inside the dialog and the guard absorbs the rest,
  // the same pattern as OptionPopup.
  screen.frame().hit(dialog, chromeAction, 0, fui::InputTouch);
  const fui::Rect band = fui::optionDialog(screen.frame(), dialog, props);
  if (sheet) drawSheetFrame(screen.target(), dialog);
  return band;
}

inline void buildSliderDialogScreen(UiAppHost::UiScreen& screen, const GfxRenderer& renderer,
                                    freeink::ui::GfxRendererTarget& uiTarget, const MappedInputManager& mappedInput,
                                    const UiSliderDialogSpec& spec) {
  namespace fui = freeink::ui;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& theme = screen.theme();

  // The readout is the dialog's hero: remap the title slot to the large sans
  // so it reads at a glance.
  uiTarget.setFont(fui::GfxRendererTarget::FONT_TITLE, NOTOSANS_18_FONT_ID);

  const bool touch = mappedInput.hasTouch();
  // Touch boards get the finger-sized pill (same as the frontlight rows); on
  // button boards the capsule is a read-only gauge driven by the keys, so a
  // slim band is enough.
  const int16_t bandHeight = touch ? 56 : 24;
  const int16_t capLh = screen.target().lineHeight(theme.smallText.font);
  const int16_t sliderH = static_cast<int16_t>(capLh + theme.spaceMd + bandHeight);
  const int16_t hintsH = touch ? 0
                               : static_cast<int16_t>(capLh * 2 + theme.spaceSm + theme.spaceMd +
                                                      (spec.hintLine3 ? capLh + theme.spaceSm : 0));

  // Dialog chrome and slots, styled exactly like OptionPopup: bordered popup
  // panel per theme frame metrics, body-font caption, [-] [+] [Confirm] as
  // one bottom row of dialog buttons ("-"/"+" fire stepAction with -/+1, so
  // the slider itself stays a bare capsule).
  fui::DialogOption options[3];
  options[0].label = "-";
  options[0].action = spec.stepAction;
  options[0].value = -1;
  options[1].label = "+";
  options[1].action = spec.stepAction;
  options[1].value = +1;
  options[2].label = tr(STR_CONFIRM);
  options[2].action = spec.okAction;
  if (metrics.outlinedButtons) options[2].state = fui::StateSelected;

  auto& props = sliderDialogChrome(screen, spec.title, spec.readout);
  props.options = touch ? options : nullptr;
  props.optionCount = touch ? 3 : 0;
  props.buttonText = theme.bodyText;
  props.buttonHeight =
      fui::clampI16(screen.target().lineHeight(theme.bodyText.font) + metrics.optionPopupSelectionVPadding * 2);
  // Square -/+ buttons; Confirm flexes into the remaining row width so its
  // label never truncates on large-font themes.
  options[0].width = props.buttonHeight;
  options[1].width = props.buttonHeight;

  // Reserve the slider band (and hint lines) as the dialog's content band;
  // optionDialog returns its rect. Same width rule as OptionPopup.
  props.contentHeight = static_cast<int16_t>(sliderH + hintsH);
  fui::Rect bounds = screen.frame().screen();
  if (metrics.optionSheet) {
    const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
    bounds = fui::makeRect(safe.x, safe.y, safe.width, safe.height);
  }
  // Measured height minus one spaceMd: texts anchor to the top and the band/
  // buttons to the bottom, so the trim comes out of the air between the
  // readout and the slider band (which already carries its endpoints line).
  const int16_t height = fui::clampI16(
      fui::optionDialogHeight(screen.target(), props, sliderDialogWidth(bounds)) - theme.spaceMd, 0, bounds.height);
  const fui::Rect band = drawSliderDialog(screen, renderer, bounds, height, props, spec.chromeAction);

  if (!touch) {
    // Two-line step hint (front buttons = fine step, side buttons = coarse
    // step) under the slider, preformatted by the caller so the layout
    // doesn't depend on a separator hidden in translated text.
    fui::TextStyle hint = theme.smallText;
    hint.align = fui::TextAlign::Center;
    const int16_t hintY = static_cast<int16_t>(band.y + sliderH + theme.spaceMd);
    if (spec.hintLine1) screen.target().text(fui::Rect{band.x, hintY, band.width, capLh}, spec.hintLine1, hint);
    if (spec.hintLine2) {
      screen.target().text(fui::Rect{band.x, static_cast<int16_t>(hintY + capLh + theme.spaceSm), band.width, capLh},
                           spec.hintLine2, hint);
    }
    if (spec.hintLine3) {
      screen.target().text(
          fui::Rect{band.x, static_cast<int16_t>(hintY + (capLh + theme.spaceSm) * 2), band.width, capLh},
          spec.hintLine3, hint);
    }
  }

  // The slider at the top of the content band: the range endpoints on a small
  // caption line, then a full-width capsule (no step buttons of its own — the
  // dialog's [-]/[+] cover exact values). Drag/tap sends dragPermille.
  const fui::Rect caption{band.x, band.y, band.width, capLh};
  fui::TextStyle endpoint = theme.smallText;
  if (spec.minLabel) screen.target().text(caption, spec.minLabel, endpoint);
  if (spec.maxLabel) {
    endpoint.align = fui::TextAlign::Right;
    screen.target().text(caption, spec.maxLabel, endpoint);
  }

  fui::CapsuleSliderProps capsule;
  capsule.value = spec.value;
  capsule.max = spec.max;
  capsule.action = spec.sliderAction;
  capsule.radius = theme.capsuleRadius;
  fui::capsuleSlider(screen.frame(),
                     fui::Rect{band.x, static_cast<int16_t>(band.y + capLh + theme.spaceMd), band.width, bandHeight},
                     capsule);
}
