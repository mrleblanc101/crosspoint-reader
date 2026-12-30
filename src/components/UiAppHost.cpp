#include "UiAppHost.h"

#include "UiAppHelpers.h"
#include "util/FocusHighlight.h"

namespace fui = freeink::ui;

UiAppHost::UiAppHost(const GfxRenderer& renderer)
    : uiTarget(makeUiTarget(renderer)), app(uiTarget, uiTarget.deviceContext()) {}

fui::ListProps UiAppHost::makeListProps() {
  fui::ListProps props;
  props.inputMask = fui::InputTouch;
  if (!focus_highlight::visible()) {
    // Only the look changes: the list still follows its selected index. Explicit
    // row styles replace what Screen::resolveListProps() makes of the theme's.
    props.rowStyles = fui::defaultListRowStyles();
    const auto selection = static_cast<fui::SelectionStyle>(UITheme::getInstance().getMetrics().listSelectionStyle);
    if (selection == fui::SelectionStyle::LightPill) {
      props.rowStyles.active.background = fui::Paint::dither(fui::Color::LightGray);
      props.rowStyles.active.foreground = fui::Paint::solid(fui::Color::Black);
    }
    props.rowStyles.selected = props.rowStyles.normal;
  }
  return props;
}

fui::Insets UiAppHost::fullWidthContentMargin() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return {static_cast<int16_t>(metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing), 0,
          static_cast<int16_t>(metrics.buttonHintsHeight), 0};
}

fui::Insets UiAppHost::safeAreaContentMargin(const GfxRenderer& renderer) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  return {static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing),
          static_cast<int16_t>(renderer.getScreenWidth() - (safe.x + safe.width)),
          static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), static_cast<int16_t>(safe.x)};
}

void UiAppHost::resetUi() {
  uiReady = false;
  bindUiFonts(uiTarget);
  applySharedUiTheme(app, uiTarget);
}

void UiAppHost::renderUi() {
  app.setDevice(uiTarget.deviceContext());
  app.render();
  uiReady = true;
}

UiAppHost::TouchRoute UiAppHost::routeTouch(const MappedInputManager& input, const bool withLongPress,
                                            const bool routeHeld) {
  TouchRoute result;  // named apart from route() — cppcheck flags the shadow
  if (!uiReady) return result;
  result.snap = touchSnapshotFrom(input, withLongPress);
  if (!result.snap.touchPressed && !result.snap.touchReleased && !(routeHeld && result.snap.touchHeld)) {
    return result;
  }
  result.routed = true;
  result.event = route(result.snap);
  return result;
}

fui::ActionEvent UiAppHost::route(const fui::InputSnapshot& snap) {
  if (!uiReady) return {};
  const auto event = app.route(snap);
  // Releases activate controls; held/pressed frames only highlight or drag.
  // Empty/disabled hit regions produce no event and therefore no feedback.
  if (event && (snap.touchReleased || snap.swipeLeft || snap.swipeRight)) {
    haptic_feedback::touchAction(event.longPress);
  }
  return event;
}
