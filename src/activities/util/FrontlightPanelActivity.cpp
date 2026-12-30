#include "FrontlightPanelActivity.h"

#include <BlePageTurner.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/SheetStyle.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "components/icons/customListIcons.h"
#include "components/icons/listIcons.h"
#include "components/icons/readerToolbarIcons.h"
#include "components/icons/systemIcons.h"
#include "util/SlideSwitch.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_BRIGHTNESS = 1;
constexpr fui::ActionId ACTION_WARMTH = 2;
constexpr fui::ActionId ACTION_TOGGLE = 3;
constexpr fui::ActionId ACTION_BRIGHTNESS_STEP = 4;
constexpr fui::ActionId ACTION_WARMTH_STEP = 5;
constexpr fui::ActionId ACTION_TILE = 6;  // value = tile index

// iOS-style geometry. The panel is a card hanging from the top of the screen:
// a grabber, full-width slider pills, then a row of quick-setting icons. The chrome
// itself is fui::sheet / fui::sliderRow; these constants only
// size the bands, and computePanelBottom() mirrors them.
constexpr int16_t kPanelSideMargin = 16;
constexpr int16_t kGrabberHeight = 5;     // fui::SheetProps default, mirrored here
constexpr int16_t kSliderRowHeight = 56;  // the pill itself (finger-sized)
constexpr int16_t kQuickControlSize = kSliderRowHeight;
constexpr int16_t kQuickIconSize = 32;
// One percent per press, on the -/+ buttons and on the physical Left/Right keys
// alike (both repeat while held), so a level can be set exactly.
constexpr int BRIGHTNESS_STEP = 1;
// The dimmest setting is 1%, not 0: turning the light off is what the lamp
// button next to the slider is for, so a 0% "on" level would only be a second,
// worse way to reach the same place.
constexpr uint8_t MIN_BRIGHTNESS = 1;

// Sheet layout, from the bottom of the status bar.
constexpr int SHEET_SIDE = 20;
constexpr int SHEET_ROW_TOP = 6;
constexpr int SHEET_ROW_PITCH = 102;  // caption, slider and the air below them
constexpr int SHEET_CAPTION_HEIGHT = 30;
constexpr int SHEET_SLIDER_OFFSET = 40;  // from the caption's top
constexpr int SHEET_STEP_GAP = 10;
constexpr int SHEET_TILE = 52;
constexpr int SHEET_TILES_AIR = 4;
constexpr int SHEET_LABEL_GAP = 6;
constexpr int SHEET_LABEL_HEIGHT = 22;
constexpr int SHEET_VALUE_HEIGHT = 19;
constexpr int SHEET_HANDLE_WIDTH = 72;
constexpr int SHEET_HANDLE_HEIGHT = 5;
constexpr int SHEET_HANDLE_MARGIN = 18;
constexpr int SHEET_RULE = 2;

bool usesSheet() { return UITheme::getInstance().getMetrics().controlSheet; }

uint8_t percentFromPermille(const int16_t permille) {
  int value = (static_cast<int>(permille) * 100 + 500) / 1000;
  if (value < 0) value = 0;
  if (value > 100) value = 100;
  return static_cast<uint8_t>(value);
}
}  // namespace

FrontlightPanelActivity::FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("FrontlightPanel", renderer, mappedInput), UiAppHost(renderer) {}

void FrontlightPanelActivity::onEnter() {
  Activity::onEnter();

  // A stored 0% predates the 1% floor (or came from the web settings): show it
  // as the floor rather than a level the slider can no longer produce. onExit
  // persists that, which is the intent — 0 is not a brightness any more.
  brightness = std::max(MIN_BRIGHTNESS, Frontlight.brightness());
  warmth = Frontlight.warmth();
  lightOn = Frontlight.isOn();
  lightOnChanged = false;

  // Seed the touch tile's restore mode from the live setting, so toggling off
  // and back on within this session returns to the mode the user had.
  if (SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) {
    touchModeRestore = SETTINGS.touchReaderControls;
  }

  resetUi();
  app.on(ACTION_BRIGHTNESS, &FrontlightPanelActivity::onBrightnessEvent, this);
  app.on(ACTION_WARMTH, &FrontlightPanelActivity::onWarmthEvent, this);
  app.on(ACTION_TOGGLE, &FrontlightPanelActivity::onToggleEvent, this);
  app.on(ACTION_BRIGHTNESS_STEP, &FrontlightPanelActivity::onBrightnessStepEvent, this);
  app.on(ACTION_WARMTH_STEP, &FrontlightPanelActivity::onWarmthStepEvent, this);
  app.on(ACTION_TILE, &FrontlightPanelActivity::onTileEvent, this);
  app.setScreen(&FrontlightPanelActivity::panelScreen, this);
  requestUpdate();
}

void FrontlightPanelActivity::persistLightSettings() {
  if (!Frontlight.present()) return;
  // brightness/warmth are always restored unconditionally on boot (see
  // main.cpp), so they never diverge from SETTINGS at onEnter() — comparing
  // against SETTINGS here only fires on a genuine user change. lightOn has
  // no such guarantee (see lightOnChanged's declaration), so it's gated on
  // the user actually having touched it this session instead.
  const bool changed = SETTINGS.frontlightBrightness != brightness || SETTINGS.frontlightWarmth != warmth ||
                       (lightOnChanged && SETTINGS.frontlightOn != (lightOn ? 1 : 0));
  if (changed) {
    SETTINGS.frontlightBrightness = brightness;
    SETTINGS.frontlightWarmth = warmth;
    if (lightOnChanged) SETTINGS.frontlightOn = lightOn ? 1 : 0;
    SETTINGS.saveToFile();
  }
}

void FrontlightPanelActivity::onExit() {
  persistLightSettings();
  Activity::onExit();
}

void FrontlightPanelActivity::onBrightnessEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  self->brightness = self->percentAt(event.dragPermille, MIN_BRIGHTNESS);
  Frontlight.setBrightness(self->brightness);
  if (!self->lightOn && !slideSwitchOwnsLight()) {
    self->lightOn = true;
    self->lightOnChanged = true;
    Frontlight.setOn(true);
  }
}

void FrontlightPanelActivity::onWarmthEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  self->warmth = self->percentAt(event.dragPermille, 0);
  Frontlight.setWarmth(self->warmth);
}

void FrontlightPanelActivity::onToggleEvent(const fui::ActionEvent&, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->toggleLight();
}

void FrontlightPanelActivity::onBrightnessStepEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->adjustBrightness(event.value);
}

void FrontlightPanelActivity::onWarmthStepEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->adjustWarmth(event.value);
}

void FrontlightPanelActivity::onTileEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->runTile(event.value);
}

void FrontlightPanelActivity::runTile(const int idx) {
  switch (idx) {
    case 0:  // Night mode (inverted output polarity, applied to the whole UI)
      SETTINGS.screenInverted = SETTINGS.screenInverted ? 0 : 1;
      SETTINGS.saveToFile();
      // Inversion rewrites every pixel; take the clean waveform so the panel
      // does not keep a ghost of the old polarity.
      cleanRefreshPending = true;
      requestUpdate();
      break;
    case 1:  // Ghost-cleanup refresh of the whole frame
      // Refreshing with the panel still up would clean a frame the user is
      // about to dismiss anyway: drop the panel first and let the repaint of
      // the screen underneath carry the clean waveform instead.
      renderer.promoteNextRefresh(HalDisplay::FULL_REFRESH);
      close();
      break;
    case 2:  // Cycle the reading orientation
      SETTINGS.orientation = static_cast<uint8_t>((SETTINGS.orientation + 1) % CrossPointSettings::ORIENTATION_COUNT);
      SETTINGS.saveToFile();
      // Only the setting changes: turning the renderer cropped the portrait-only
      // screens the panel opens over. The reader reflows on its next loop().
      requestUpdate();
      break;
    case 3:  // Touch reader controls (for reading with the palm on the glass)
      // Toggles the existing Settings -> Controls option, nothing lower-level:
      // that setting only governs the reader's tap/swipe handling, so the
      // panel's own gestures (including the swipe that reopens it) keep
      // working while it is off. Off remembers the mode (Tap/Swipe/Inverted
      // Tap) so toggling back does not stomp the user's choice.
      if (SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) {
        touchModeRestore = SETTINGS.touchReaderControls;
        SETTINGS.touchReaderControls = CrossPointSettings::TOUCH_READER_OFF;
      } else {
        SETTINGS.touchReaderControls = touchModeRestore;
      }
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case 4:  // Bluetooth page turner
      if (!bleturner::status().compiledIn) break;
      SETTINGS.ble.enabled = SETTINGS.ble.enabled ? 0 : 1;
      // The panel suspends the radio; tick() reconnects in an eligible screen.
      if (!SETTINGS.ble.enabled) bleturner::switchOff();
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    default:
      break;
  }
}

void FrontlightPanelActivity::adjustBrightness(const int delta) {
  int next = static_cast<int>(brightness) + delta;
  if (next < MIN_BRIGHTNESS) next = MIN_BRIGHTNESS;
  if (next > 100) next = 100;
  if (next == brightness) return;
  brightness = static_cast<uint8_t>(next);
  Frontlight.setBrightness(brightness);
  if (!lightOn && !slideSwitchOwnsLight()) {
    lightOn = true;
    lightOnChanged = true;
    Frontlight.setOn(true);
  }
  requestUpdate();
}

void FrontlightPanelActivity::adjustWarmth(const int delta) {
  int next = static_cast<int>(warmth) + delta;
  if (next < 0) next = 0;
  if (next > 100) next = 100;
  if (next == warmth) return;
  warmth = static_cast<uint8_t>(next);
  Frontlight.setWarmth(warmth);
  requestUpdate();
}

void FrontlightPanelActivity::toggleLight() {
  lightOn = !lightOn;
  lightOnChanged = true;
  Frontlight.setOn(lightOn);
  requestUpdate();
}

void FrontlightPanelActivity::close() { finish(); }

bool FrontlightPanelActivity::handleHomeGesture() {
  close();
  return true;
}

void FrontlightPanelActivity::loop() {
  const auto touch = routeTouch(mappedInput, false, /*routeHeld=*/true);
  if (touch.routed) {
    if (app.invalidated()) requestUpdate();
    if (touch) {
      if (touch.event.dragPermille >= 0) draggingSlider = true;
      return;
    }
    // Swipe up dismisses the sheet, the way it was pulled down from the top
    // edge. draggingSlider keeps a fast slider flick from closing it.
    if (!draggingSlider && mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up) {
      close();
      return;
    }
    // panelBottom > 0 guards the frame the sheet opens in: the release that
    // opened it (a status-bar tap) is still in the input snapshot when the panel
    // runs its first loop(), and panelBottom is only known once render() has
    // measured the layout — so at 0 that release read as "tapped below the
    // sheet" and closed it again before it was ever drawn.
    if (touch.snap.touchReleased && !draggingSlider && panelBottom > 0 && touch.snap.touchY >= panelBottom) {
      close();
      return;
    }
  }
  if (draggingSlider) {
    if (!touch.snap.touchHeld) {
      draggingSlider = false;
      cleanRefreshPending = true;
      requestUpdate();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  if (!Frontlight.present()) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!slideSwitchOwnsLight()) toggleLight();
    return;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left},
                                       [this] { adjustBrightness(-BRIGHTNESS_STEP); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right},
                                       [this] { adjustBrightness(BRIGHTNESS_STEP); });
}

uint8_t FrontlightPanelActivity::percentAt(const int16_t permille, const uint8_t minimum) const {
  if (!usesSheet()) return std::max(minimum, percentFromPermille(permille));
  return static_cast<uint8_t>(minimum + sliderStepAt(permille, sliderTrackWidth, SHEET_SLIDER_THUMB, 101 - minimum));
}

bool FrontlightPanelActivity::tileOwnedBySwitch(const int id) const {
  return (id == 0 && slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_NIGHT_MODE)) ||
         (id == 3 && slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_TOUCH_CONTROLS));
}

int FrontlightPanelActivity::computePanelBottom() const {
  if (usesSheet()) {
    int y = sheetTilesTop();
    if (mappedInput.hasTouch()) y += SHEET_TILE + SHEET_LABEL_GAP + SHEET_LABEL_HEIGHT + SHEET_VALUE_HEIGHT;
    return y + 2 * SHEET_HANDLE_MARGIN + SHEET_HANDLE_HEIGHT + SHEET_RULE;
  }
  const auto tokens = uiThemeTokens(uiTarget);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int16_t lineHeight = uiTarget.lineHeight(tokens.smallText.font);
  // Slim battery band + the air around it (mirrors buildPanelScreen).
  const int y0 = std::max<int>(metrics.batteryHeight, lineHeight);
  int y = tokens.spaceMd + y0 + tokens.spaceMd;
  if (Frontlight.present()) {
    // Screen::sliderRow reserves caption + spaceMd + control band, then a
    // spaceMd gap; addSliderRow() adds one more spaceMd of air after each row.
    y += lineHeight + tokens.spaceMd + kSliderRowHeight + 2 * tokens.spaceMd;  // brightness
    if (Frontlight.hasColorTemperature()) {
      y += lineHeight + tokens.spaceMd + kSliderRowHeight + 2 * tokens.spaceMd;  // warmth
    }
    y += tokens.spaceSm;
  }
  // Icons are touch targets, so a buttons-only board gets no row and the
  // sheet is exactly the frontlight controls.
  if (mappedInput.hasTouch()) y += kQuickControlSize;
  // The sheet's grabber band: content margin + grabber + air to the edge.
  // buildPanelScreen() feeds the same theme spacings into SheetProps.
  y += 2 * (tokens.spaceLg + tokens.spaceMd) + kGrabberHeight;
  return y;
}

void FrontlightPanelActivity::panelScreen(UiScreen& screen, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->buildPanelScreen(screen);
}

void FrontlightPanelActivity::addSliderRow(UiScreen& screen, const char* label, const uint8_t value,
                                           const fui::ActionId sliderAction, const fui::ActionId stepAction,
                                           const bool showToggle) {
  // Live percentage readout. The row draws before this call returns
  // (immediate mode), so borrowing a stack buffer is safe.
  char pct[8];
  snprintf(pct, sizeof(pct), "%u%%", static_cast<unsigned>(value));

  // rowProps is a member (fui::SliderRowProps embeds a 324-byte StyleSet, well
  // past the 256-byte budget a local gets — AGENTS.md). Every field that
  // varies between the two rows is reassigned here; the rest keep their
  // constructed defaults, which already match the panel's card language.
  rowProps.label = label;
  rowProps.value = pct;
  rowProps.sliderValue = value;
  rowProps.sliderAction = sliderAction;
  rowProps.decrement = stepAction;
  rowProps.increment = stepAction;
  rowProps.decrementValue = -BRIGHTNESS_STEP;
  rowProps.incrementValue = BRIGHTNESS_STEP;
  if (showToggle) {
    // Lamp on/off after the +: the sliders set the level, this kills the light
    // outright. Filled glyph = on, outline = off.
    rowProps.toggleAction = ACTION_TOGGLE;
    rowProps.toggleIcon = fui::bitmapFromIcon(lightOn ? icon_sun_filled_32 : icon_sun_32);
  } else {
    rowProps.toggleAction = fui::NO_ACTION;
    rowProps.toggleIcon = fui::BitmapRef{};
  }
  screen.sliderRow(rowProps, kSliderRowHeight);
  // The wrapper's own trailing gap is one spaceMd; double it so the rows
  // breathe — a control band this tall reads cramped at the list cadence.
  screen.spacer(screen.theme().spaceMd);
}

int FrontlightPanelActivity::sheetTop() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return metrics.topPadding + metrics.batteryBarHeight + BoardConfig::ACTIVE.headerOffsetY;
}

int FrontlightPanelActivity::sheetTilesTop() const {
  const int rows = !Frontlight.present() ? 0 : Frontlight.hasColorTemperature() ? 2 : 1;
  return sheetTop() + SHEET_ROW_TOP + rows * SHEET_ROW_PITCH + SHEET_TILES_AIR;
}

void FrontlightPanelActivity::addSheetSlider(UiScreen& screen, const int top, const char* label, const uint8_t value,
                                             const uint8_t minimum, const fui::ActionId sliderAction,
                                             const fui::ActionId stepAction) {
  auto& target = screen.target();
  const Rect content = UITheme::getContentArea(renderer);
  const int left = content.x + SHEET_SIDE;
  const int width = content.width - 2 * SHEET_SIDE;
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);

  fui::TextStyle style;
  style.font = fui::GfxRendererTarget::FONT_BODY;
  style.bold = true;
  const int labelWidth = target.measureText(style.font, label, style).width;
  target.text(fui::makeRect(left, top, labelWidth + 1, SHEET_CAPTION_HEIGHT), label, style);
  constexpr int GAP = 10;
  constexpr int DOT = 4;
  int x = left + labelWidth + GAP;
  target.fill(fui::makeRect(x, top + (SHEET_CAPTION_HEIGHT - DOT) / 2, DOT, DOT), ink, DOT / 2);
  x += DOT + GAP;
  char percent[8];
  snprintf(percent, sizeof(percent), "%u%%", static_cast<unsigned>(value));
  fui::TextStyle numbers;
  numbers.font = fui::GfxRendererTarget::FONT_LABEL;
  target.text(fui::makeRect(x, top, 80, SHEET_CAPTION_HEIGHT), percent, numbers);

  const int y = top + SHEET_SLIDER_OFFSET;
  const fui::Rect minus = fui::makeRect(left, y, SHEET_SLIDER_HEIGHT, SHEET_SLIDER_HEIGHT);
  const fui::Rect plus = fui::makeRect(left + width - SHEET_SLIDER_HEIGHT, y, SHEET_SLIDER_HEIGHT, SHEET_SLIDER_HEIGHT);
  constexpr int SIGN = 20;
  constexpr int SIGN_WEIGHT = 3;
  for (const fui::Rect& button : {minus, plus}) {
    target.stroke(button, ink, 2, SHEET_BUTTON_RADIUS);
    target.fill(fui::makeRect(button.x + (button.width - SIGN) / 2, button.y + (button.height - SIGN_WEIGHT) / 2, SIGN,
                              SIGN_WEIGHT),
                ink);
  }
  target.fill(
      fui::makeRect(plus.x + (plus.width - SIGN_WEIGHT) / 2, plus.y + (plus.height - SIGN) / 2, SIGN_WEIGHT, SIGN),
      ink);
  screen.frame().hit(minus, stepAction, -BRIGHTNESS_STEP, fui::InputTouch);
  screen.frame().hit(plus, stepAction, BRIGHTNESS_STEP, fui::InputTouch);

  const int trackX = minus.right() + SHEET_STEP_GAP;
  const fui::Rect track = fui::makeRect(trackX, y, plus.x - SHEET_STEP_GAP - trackX, SHEET_SLIDER_HEIGHT);
  sliderTrackWidth = track.width;
  drawSheetSlider(target, track, value - minimum, 101 - minimum);
  screen.frame().hit(track, sliderAction, 0, fui::InputTouch | fui::InputDrag);
}

void FrontlightPanelActivity::addSheetTiles(UiScreen& screen, const int top) {
  struct Tile {
    int id;  // of runTile()
    const freeink::Icon* icon;
    const char* label;
    bool on;
    bool hasState;
  };
  const bool touchOn = SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF;
  const bool bleOn = SETTINGS.ble.enabled != 0;
  const Tile tiles[] = {
      {0, &icon_system_moon_28, tr(STR_NIGHT_MODE), SETTINGS.screenInverted != 0, true},
      {1, &icon_system_refresh_28, tr(STR_FORCE_REFRESH), false, false},
      {3, &icon_system_pointer_28, tr(STR_PANEL_TOUCH), touchOn, true},
      {4, bleOn ? &icon_system_bluetooth_28 : &icon_system_bluetooth_off_28, tr(STR_PANEL_BLUETOOTH), bleOn, true},
  };
  const int count = bleturner::status().compiledIn ? 4 : 3;

  auto& target = screen.target();
  const Rect content = UITheme::getContentArea(renderer);
  const int left = content.x + SHEET_SIDE;
  const int width = content.width - 2 * SHEET_SIDE;
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const fui::Paint paper = fui::Paint::solid(fui::Color::White);
  fui::TextStyle labelStyle;
  labelStyle.font = FONT_LIST_LABEL;
  labelStyle.align = fui::TextAlign::Center;
  fui::TextStyle valueStyle;
  valueStyle.align = fui::TextAlign::Center;

  // One name too long for its tile makes all of them small.
  for (int i = 0; i < count; ++i) {
    if (tiles[i].hasState && target.measureText(labelStyle.font, tiles[i].label, labelStyle).width > width / count) {
      labelStyle.font = FONT_LIST_DETAIL;
      break;
    }
  }

  for (int i = 0; i < count; ++i) {
    const Tile& tile = tiles[i];
    const int slotX = left + width * i / count;
    const int slotWidth = left + width * (i + 1) / count - slotX;
    const fui::Rect button = fui::makeRect(slotX + (slotWidth - SHEET_TILE) / 2, top, SHEET_TILE, SHEET_TILE);
    if (tile.on) {
      target.fill(button, ink, SHEET_BUTTON_RADIUS);
    } else {
      target.stroke(button, ink, 2, SHEET_BUTTON_RADIUS);
    }
    target.bitmap(fui::makeRect(button.x + (SHEET_TILE - tile.icon->w) / 2, button.y + (SHEET_TILE - tile.icon->h) / 2,
                                tile.icon->w, tile.icon->h),
                  fui::bitmapFromIcon(*tile.icon), fui::BitmapMode::Center, tile.on ? paper : ink);
    const int labelTop = button.bottom() + SHEET_LABEL_GAP;
    // Without a state below it, the name may take both lines.
    labelStyle.maxLines = tile.hasState ? 1 : 2;
    const int labelHeight = tile.hasState ? SHEET_LABEL_HEIGHT : SHEET_LABEL_HEIGHT + SHEET_VALUE_HEIGHT;
    // A name on one line may use the empty edge of the tiles beside it.
    const int spill = tile.hasState ? SHEET_SIDE / 2 : 0;
    target.text(fui::makeRect(slotX - spill, labelTop, slotWidth + 2 * spill, labelHeight), tile.label, labelStyle);
    if (tile.hasState) {
      const char* const value = tile.on ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
      valueStyle.font = monoFontFor(value);
      target.text(fui::makeRect(slotX, labelTop + SHEET_LABEL_HEIGHT, slotWidth, SHEET_VALUE_HEIGHT), value,
                  valueStyle);
    }
    // A tile whose function the slide switch owns shows its state but takes no tap.
    if (!tileOwnedBySwitch(tile.id)) {
      screen.frame().hit(fui::makeRect(slotX, top, slotWidth, labelTop + SHEET_LABEL_HEIGHT + SHEET_VALUE_HEIGHT - top),
                         ACTION_TILE, static_cast<int16_t>(tile.id), fui::InputTouch);
    }
  }
}

void FrontlightPanelActivity::buildSheet(UiScreen& screen) {
  auto& target = screen.target();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const fui::Paint paper = fui::Paint::solid(fui::Color::White);
  const int screenWidth = renderer.getScreenWidth();
  target.fill(fui::makeRect(0, 0, screenWidth, panelBottom), paper);
  darkenPage(renderer, 0, panelBottom, screenWidth, renderer.getScreenHeight() - panelBottom);
  UITheme::getInstance().getTheme().BaseTheme::drawHeader(
      renderer, Rect{0, metrics.topPadding, screenWidth, metrics.homeTopPadding - metrics.topPadding}, nullptr);

  if (Frontlight.present()) {
    int top = sheetTop() + SHEET_ROW_TOP;
    addSheetSlider(screen, top, tr(STR_BRIGHTNESS), brightness, MIN_BRIGHTNESS, ACTION_BRIGHTNESS,
                   ACTION_BRIGHTNESS_STEP);
    if (!slideSwitchOwnsLight()) {
      const Rect content = UITheme::getContentArea(renderer);
      const int right = content.x + content.width - SHEET_SIDE;
      drawSheetSwitch(target, right, top + SHEET_CAPTION_HEIGHT / 2, lightOn, ink, paper);
      constexpr int HIT_WIDTH = 72;
      screen.frame().hit(fui::makeRect(right - HIT_WIDTH, sheetTop(), HIT_WIDTH, SHEET_ROW_TOP + SHEET_CAPTION_HEIGHT),
                         ACTION_TOGGLE, 0, fui::InputTouch);
    }
    if (Frontlight.hasColorTemperature()) {
      top += SHEET_ROW_PITCH;
      addSheetSlider(screen, top, tr(STR_WARMTH), warmth, 0, ACTION_WARMTH, ACTION_WARMTH_STEP);
    }
  }
  if (mappedInput.hasTouch()) addSheetTiles(screen, sheetTilesTop());

  target.fill(fui::makeRect((screenWidth - SHEET_HANDLE_WIDTH) / 2,
                            panelBottom - SHEET_RULE - SHEET_HANDLE_MARGIN - SHEET_HANDLE_HEIGHT, SHEET_HANDLE_WIDTH,
                            SHEET_HANDLE_HEIGHT),
              ink, 2);
  target.fill(fui::makeRect(0, panelBottom - SHEET_RULE, screenWidth, SHEET_RULE), ink);
}

void FrontlightPanelActivity::buildPanelScreen(UiScreen& screen) {
  if (usesSheet()) {
    buildSheet(screen);
    return;
  }
  const auto& theme = screen.theme();

  // Sheet chrome first: the card body, the 2px rule along its bottom edge, and
  // the grabber on the edge the sheet is dragged from. Screen::sheet() also
  // clamps the content area to the sheet, so every band below lays out inside
  // it. (No header: the panel is a floating card, and its own grabber says
  // what it is.)
  fui::SheetProps sheetProps;
  // Keep equal padding above and below the grabber.
  sheetProps.grabberMargin = static_cast<int16_t>(theme.spaceLg + theme.spaceMd);
  sheetProps.grabberInset = sheetProps.grabberMargin;
  screen.sheet(sheetProps, static_cast<int16_t>(panelBottom));
  screen.insetContent(fui::Insets{0, kPanelSideMargin, 0, kPanelSideMargin});

  // Reuse the exact battery renderer and header rectangle used by Home. Call
  // the base implementation directly because RoundedRaff suppresses its
  // untitled Home header.
  {
    const auto& metrics = UITheme::getInstance().getMetrics();
    screen.spacer(theme.spaceMd);
    const int16_t bandH = std::max<int16_t>(static_cast<int16_t>(metrics.batteryHeight),
                                            screen.target().lineHeight(theme.smallText.font));
    screen.takeTop(bandH, theme.spaceMd);
    UITheme::getInstance().getTheme().BaseTheme::drawHeader(
        renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.homeTopPadding - metrics.topPadding},
        nullptr);
  }

  if (Frontlight.present()) {
    addSliderRow(screen, tr(STR_BRIGHTNESS), brightness, ACTION_BRIGHTNESS, ACTION_BRIGHTNESS_STEP,
                 /*showToggle=*/!slideSwitchOwnsLight());
    if (Frontlight.hasColorTemperature()) {
      addSliderRow(screen, tr(STR_WARMTH), warmth, ACTION_WARMTH, ACTION_WARMTH_STEP, /*showToggle=*/false);
    }
    screen.spacer(theme.spaceSm);
  }

  // Match the reader toolbar's equal icon slots; the full slot is the touch target.
  if (mappedInput.hasTouch()) {
    const int tileCount = bleturner::status().compiledIn ? kTileCount : kTileCount - 1;
    const fui::BitmapRef icons[kTileCount] = {
        fui::bitmapFromIcon(icon_moon_32), fui::bitmapFromIcon(icon_refresh_cw_32),
        fui::bitmapFromIcon(icon_reader_text_24), fui::bitmapFromIcon(icon_pointer_32),
        fui::bitmapFromIcon(SETTINGS.ble.enabled ? icon_bluetooth_32 : icon_bluetooth_off_32)};
    const bool enabled[kTileCount] = {SETTINGS.screenInverted != 0, false, false,
                                      SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF,
                                      SETTINGS.ble.enabled != 0};
    static constexpr fui::Rotation rotations[] = {fui::Rotation::None, fui::Rotation::CCW90, fui::Rotation::R180,
                                                  fui::Rotation::CW90};
    // The underline rotates around the same 32px square as the toolbar's T.
    static constexpr fui::Rect underlines[] = {{4, 29, 24, 3}, {29, 4, 3, 24}, {4, 0, 24, 3}, {0, 4, 3, 24}};
    // The panel inherits the current screen rotation until the reader resumes.
    constexpr int orientationCount = CrossPointSettings::ORIENTATION_COUNT;
    const int preview = (SETTINGS.orientation + orientationCount - renderer.getOrientation()) % orientationCount;
    const fui::Rect row = screen.takeTop(kQuickControlSize);
    const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
    for (int id = 0; id < tileCount; ++id) {
      const int16_t left = static_cast<int16_t>(row.x + row.width * id / tileCount);
      const int16_t right = static_cast<int16_t>(row.x + row.width * (id + 1) / tileCount);
      const fui::Rect slot{left, row.y, static_cast<int16_t>(right - left), row.height};
      const fui::Rect control{static_cast<int16_t>(slot.x + (slot.width - kQuickControlSize) / 2), row.y,
                              kQuickControlSize, kQuickControlSize};
      if (enabled[id]) {
        screen.target().fill(control, ink, theme.controlRadius);
      } else {
        screen.target().stroke(control, ink, 2, theme.controlRadius);
      }
      const fui::Rect iconRect{static_cast<int16_t>(control.x + (control.width - kQuickIconSize) / 2),
                               static_cast<int16_t>(control.y + (control.height - kQuickIconSize) / 2), kQuickIconSize,
                               kQuickIconSize};
      const fui::Paint foreground = fui::Paint::solid(enabled[id] ? fui::Color::White : fui::Color::Black);
      screen.target().bitmap(iconRect, icons[id], fui::BitmapMode::Center, foreground,
                             id == 2 ? rotations[preview] : fui::Rotation::None);
      if (id == 2) {
        const auto& line = underlines[preview];
        screen.target().fill(fui::Rect{static_cast<int16_t>(iconRect.x + line.x),
                                       static_cast<int16_t>(iconRect.y + line.y), line.width, line.height},
                             ink);
      }
      // A tile whose function the slide switch owns shows its state but takes no tap.
      if (!tileOwnedBySwitch(id)) screen.frame().hit(slot, ACTION_TILE, static_cast<int16_t>(id), fui::InputTouch);
    }
  }
}

void FrontlightPanelActivity::render(RenderLock&&) {
  panelBottom = computePanelBottom();

  // fui::sheet draws the card body, its bottom rule, and the grabber during
  // renderUi(); the battery band at the card's top is part of the screen build.
  renderUi();

  // A tile that rewrote the whole frame (night mode) re-drives every pixel
  // once; ordinary repaints stay on the fast path. HALF: strong enough to
  // flip the whole frame's polarity without the FULL waveform's blackout
  // flash. Any faint residue clears with the panel's dedicated refresh tile
  // or the next scheduled clean refresh.
  renderer.displayBuffer(cleanRefreshPending ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanRefreshPending = false;
}
