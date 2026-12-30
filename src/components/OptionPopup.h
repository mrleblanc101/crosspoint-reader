#pragma once
#include <I18n.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "GfxRenderer.h"
#include "MappedInputManager.h"
#include "components/MessagePage.h"
#include "components/SheetStyle.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/navIcons.h"
#include "util/FocusHighlight.h"

// currentIndex is the option in use, which sheets and touch readers mark with a check;
// pass NO_CURRENT_OPTION for a list of actions.
//
// Modal option picker drawn over the current screen (no clear) via
// fui::optionDialog. Touch hit-testing is the SDK's InteractionBuffer: each
// render registers the option buttons (plus a chrome guard rect) on the render
// task, and handleInput routes touch snapshots against that table on the loop
// task, gated by the uiReady handshake (same pattern as UiListActivity).
// render() builds into InteractionBuffer's non-published generation
// (beginPublishCycle()) and publishes it only once every hit() call for the
// frame is done (publish()), so handleInput()'s routePublished()/
// publishedData() reads on the loop task always see a complete table, never
// one render is mid-rebuilding. uiReady closes when show() replaces the
// popup's data, then stays open across ordinary repaints after the first
// publication so a release cannot be dropped during a highlight repaint.
class OptionPopup {
 public:
  static constexpr int NO_CURRENT_OPTION = -1;

  void show(StrId titleId, const StrId* optionIds, int optionCount, int currentIndex,
            std::function<void(int)> onSelect) {
    title = I18N.get(titleId);
    headline.clear();
    ownedStrings.resize(optionCount);
    for (int i = 0; i < optionCount; i++) {
      ownedStrings[i] = I18N.get(optionIds[i]);
    }
    activate(currentIndex, std::move(onSelect));
  }

  void show(const char* titleStr, const char* const* options, int optionCount, int currentIndex,
            std::function<void(int)> onSelect) {
    title = titleStr;
    headline.clear();
    ownedStrings.resize(optionCount);
    for (int i = 0; i < optionCount; i++) {
      ownedStrings[i] = options[i];
    }
    activate(currentIndex, std::move(onSelect));
  }

  // As above, plus a subject line inside the dialog (a book or event title).
  // It wraps to several lines under the caption; the dialog grows to fit.
  void show(const char* titleStr, const char* headlineStr, const char* const* options, int optionCount,
            int currentIndex, std::function<void(int)> onSelect) {
    show(titleStr, options, optionCount, currentIndex, std::move(onSelect));
    headline = headlineStr ? headlineStr : "";
  }

  // Message dialog: a wrapped body under the (optional) title and subject line,
  // like the Wi-Fi forget-network prompt. Pass an empty title for a
  // message-only look.
  void showMessage(const char* titleStr, const char* messageStr, const char* const* options, int optionCount,
                   int currentIndex, std::function<void(int)> onSelect, const char* headlineStr = nullptr) {
    show(titleStr, headlineStr, options, optionCount, currentIndex, std::move(onSelect));
    message = messageStr ? messageStr : "";
  }

  void show(StrId titleId, std::vector<std::string> options, int currentIndex, std::function<void(int)> onSelect) {
    title = I18N.get(titleId);
    headline.clear();
    ownedStrings = std::move(options);
    activate(currentIndex, std::move(onSelect));
  }

  bool handleInput(MappedInputManager& input, const std::function<void()>& requestUpdate) {
    if (!active) return false;

    const freeink::ui::InputSnapshot snap = touchSnapshotFrom(input);
    if (snap.touchPressed || snap.touchReleased || snap.touchHeld) {
      // Interactions are registered on the render task; only route once the
      // first render after show() has populated the table (uiReady handshake).
      if (uiReady) {
        const freeink::ui::ActionEvent event = interactions.routePublished(snap);
        if (event && event.action == ACTION_OPTION) {
          // Tap released on an option: select it, fire, dismiss.
          selectedIndex = event.value;
          confirmSelection();
          haptic_feedback::touchAction();
          requestUpdate();
          return true;
        }
        if (event && event.action == ACTION_CHROME) {
          // Taps on the dialog chrome (title, padding) keep the popup open.
          return true;
        }
        if (snap.touchReleased && snap.touchX >= 0) {
          // Tap released outside the dialog: dismiss without firing. Swipe-end
          // releases arrive with -1,-1 coords and fall through (no dismiss).
          active = false;
          haptic_feedback::touchAction();
          requestUpdate();
          return true;
        }
      }
      if (!snap.touchReleased || snap.touchX >= 0) return true;
    }

    const auto swipe = input.wasSwipe();
    if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
      const int rows = visibleOptions.load();
      pendingScroll.fetch_add(swipe == MappedInputManager::SwipeDir::Up ? rows : -rows);
      requestUpdate();
      return true;
    }

    return handleButtons(input.wasPressed(MappedInputManager::Button::NavPrevious),
                         input.wasPressed(MappedInputManager::Button::NavNext),
                         input.wasReleased(MappedInputManager::Button::Confirm),
                         input.wasReleased(MappedInputManager::Button::Back), requestUpdate);
  }

  bool handleButtons(const bool previous, const bool next, const bool confirm, const bool back,
                     const std::function<void()>& requestUpdate) {
    if (!active) return false;
    const int count = static_cast<int>(ownedStrings.size());
    if (previous) {
      selectedIndex = (selectedIndex - 1 + count) % count;
      pendingScroll = 0;
      followSelection = true;
      requestUpdate();
      return true;
    } else if (next) {
      selectedIndex = (selectedIndex + 1) % count;
      pendingScroll = 0;
      followSelection = true;
      requestUpdate();
      return true;
    } else if (confirm) {
      confirmSelection();
      requestUpdate();
      return true;
    } else if (back) {
      active = false;
      requestUpdate();
      return true;
    }
    return true;
  }

  bool processRender(GfxRenderer& renderer, const MappedInputManager& input) const {
    if (!active) return false;
    const auto popupLabels = input.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, popupLabels.btn1, popupLabels.btn2, popupLabels.btn3, popupLabels.btn4);
    render(renderer, true);
    renderer.displayBuffer();
    return true;
  }

  // hasButtonHints: the caller drew hints beside the popup, as processRender() does.
  void render(const GfxRenderer& renderer, const bool hasButtonHints = false) const {
    if (!active) return;
    namespace fui = freeink::ui;

    // Per-render target: a GfxRendererTarget is a renderer reference plus
    // three font ids, so rebuilding it here is trivially cheap and always
    // tracks the live orientation and uiScale fonts; a target held across
    // show() would stale-bind both after a rotation or scale change.
    fui::GfxRendererTarget target = makeUiTarget(renderer);
    const fui::ThemeTokens& theme = refreshSharedUiThemeTokens(target);
    // Frame stores a const DeviceContext&; keep it in a local that outlives
    // the frame (a deviceContext() temporary would dangle).
    const fui::DeviceContext device = target.deviceContext();
    // Routing happens on the loop task against the member buffer; the frame
    // itself never dispatches, so it gets an empty snapshot.
    const fui::InputSnapshot noInput{};

    // Builds into the generation handleInput()'s routePublished()/
    // publishedData() aren't currently reading, so the loop task never sees
    // this table mid-rebuild — see publish() below and
    // InteractionBuffer::beginPublishCycle().
    interactions.beginPublishCycle();
    fui::Frame<INTERACTION_CAPACITY> frame(target, device, noInput, interactions);

    const auto& metrics = UITheme::getInstance().getMetrics();
    if (metrics.optionSheet && (prompt || !message.empty()) && ownedStrings.size() <= size_t{MAX_PROMPT_OPTIONS}) {
      renderPrompt(renderer, frame, hasButtonHints);
      interactions.publish();
      uiReady = true;
      return;
    }
    const int count = static_cast<int>(ownedStrings.size());
    fui::DialogOption options[MAX_VISIBLE_OPTIONS];

    fui::OptionDialogProps props;
    props.title = title.empty() ? nullptr : title.c_str();
    props.headline = headline.empty() ? nullptr : headline.c_str();
    if (!message.empty()) {
      props.message = message.c_str();
      props.messageText.font = fui::GfxRendererTarget::FONT_BODY;
      props.messageText.align = fui::TextAlign::Center;
      props.messageText.maxLines = 6;
    }
    props.options = options;
    props.optionCount = 1;
    props.verticalOptions = true;
    // Touch only: physical buttons stay on the legacy wrap/confirm path above,
    // so the buffer never competes with it for focus/confirm dispatch.
    props.inputMask = fui::InputTouch;
    props.titleText.font = fui::GfxRendererTarget::FONT_BODY;
    props.titleText.bold = true;
    props.titleText.align = fui::TextAlign::Center;
    // Captions like "Remove from Recent Books?" overflow the narrow portrait
    // dialog in one line; let them wrap and the panel grow.
    props.titleText.maxLines = 2;
    props.headlineText.font = fui::GfxRendererTarget::FONT_BODY;
    props.headlineText.align = fui::TextAlign::Center;
    props.headlineText.maxLines = 3;
    props.buttonText.font = fui::GfxRendererTarget::FONT_BODY;
    const int16_t innerPadding = static_cast<int16_t>(metrics.optionPopupInnerPadding);
    props.padding = fui::Insets{innerPadding, innerPadding, innerPadding, innerPadding};
    props.gap = static_cast<int16_t>(metrics.optionPopupItemSpacing);
    // Rounded invert-fill themes use a black pill, not the default gray focus cursor.
    if (theme.listSelectionStyle == fui::SelectionStyle::InvertFill && theme.listRowRadius > 0) {
      props.buttonStyles = fui::defaultButtonStyles();
      props.buttonStyles.focused = props.buttonStyles.selected;
      fui::setStyleRadius(props.buttonStyles, theme.listRowRadius);
    }
    // defaultPopupStyles() has no border, so opt in using the per-theme frame metrics.
    props.styles = fui::defaultPopupStyles();
    props.styles.normal.border = fui::Paint::solid(fui::Color::Black);
    props.styles.normal.borderWidth = static_cast<uint8_t>(metrics.popupFrameThickness);
    props.styles.normal.radius = static_cast<uint8_t>(metrics.popupCornerRadius);
    props.styles.selected = props.styles.normal;
    props.styles.focused = props.styles.normal;
    props.styles.active = props.styles.normal;
    props.styles.disabled = props.styles.normal;
    props.buttonHeight =
        fui::clampI16(target.lineHeight(fui::GfxRendererTarget::FONT_BODY) + metrics.optionPopupSelectionVPadding * 2);

    // A sheet lists choices as left-aligned rows and prompts as outlined buttons.
    const bool sheet = metrics.optionSheet;
    const bool sheetRows = sheet && message.empty() && !prompt;
    if (sheet) applySheetStyle(props, theme, sheetRows);
    if (sheet && !icons.empty()) {
      props.headlineText.font = FONT_LIST_DETAIL;
      props.headlineText.maxLines = 1;
    }

    // Fixed fraction of the screen, clamped by the theme's side margins. A
    // button label has one line and is cut off when it is too wide.
    const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
    const fui::Rect screen{fui::clampI16(safe.x), fui::clampI16(safe.y), fui::clampI16(safe.width),
                           fui::clampI16(safe.height)};
    const int16_t width = sheet ? screen.width
                                : fui::clampI16(std::min<int>(screen.width * 3 / 4,
                                                              screen.width - metrics.optionPopupDialogSideMargin * 2));
    const int singleOptionHeight = fui::optionDialogHeight(target, props, width);
    const int maxHeight = screen.height - metrics.optionPopupDialogSideMargin * 2;
    const int visibleCount = std::clamp(1 + (maxHeight - singleOptionHeight) / (props.buttonHeight + props.gap), 1,
                                        std::min(count, MAX_VISIBLE_OPTIONS));
    const bool follow = followSelection.exchange(false);
    const int selected = selectedIndex.load();
    const int shownSelection = focus_highlight::visible() ? selected : -1;
    if (follow) {
      firstOption = fui::listTopIndexFor(selected, firstOption, visibleCount, count);
    }
    const int scroll = std::clamp(pendingScroll.exchange(0), -count, count);
    firstOption = std::clamp(firstOption + scroll, 0, count - visibleCount);
    visibleOptions = visibleCount;
    for (int row = 0; row < visibleCount; ++row) {
      const int index = firstOption + row;
      // The SDK centers button labels, so sheet rows draw their own.
      options[row].label = sheetRows ? nullptr : ownedStrings[index].c_str();
      // Sheet rows are wider than the SDK's buttons and register themselves.
      options[row].action = sheetRows ? fui::NO_ACTION : ACTION_OPTION;
      options[row].value = index;
      options[row].state = index == shownSelection ? fui::StateFocused : fui::StateNormal;
    }
    if (!message.empty()) {
      // A prompt's answers must stay readable: use the small font when a
      // translation is too wide for the button.
      const fui::Insets buttonPadding = fui::ButtonProps{}.padding;
      const int labelWidth =
          width - props.padding.left - props.padding.right - buttonPadding.left - buttonPadding.right;
      for (int row = 0; row < visibleCount; ++row) {
        if (target.measureText(fui::GfxRendererTarget::FONT_BODY, options[row].label, props.buttonText).width >
            labelWidth) {
          props.buttonText.font = fui::GfxRendererTarget::FONT_SMALL;
          break;
        }
      }
    }
    props.optionCount = static_cast<uint8_t>(visibleCount);
    const int16_t height = fui::optionDialogHeight(target, props, width);
    const fui::Rect dialogRect = sheet ? fui::Rect{screen.x, fui::clampI16(screen.bottom() - height), width, height}
                                       : fui::centeredRect(screen, fui::Size{width, height});

    if (sheet) drawSheetScrim(renderer, dialogRect.y, hasButtonHints);

    // Chrome guard first, options after: route() scans newest-first, so the
    // option buttons win inside the dialog and the guard absorbs the rest.
    frame.hit(dialogRect, ACTION_CHROME, 0, fui::InputTouch);
    fui::optionDialog(frame, dialogRect, props);
    if (sheet) drawSheetFrame(target, dialogRect);
    if (sheetRows) drawSheetRows(frame, dialogRect, props, theme.listSeparator, visibleCount, shownSelection);
    if (!sheet && BoardConfig::hasTouch() && message.empty()) {
      drawCurrentMark(target, dialogRect, props, visibleCount, shownSelection);
    }
    if (visibleCount < count) {
      constexpr int16_t barWidth = 4;
      const int trackHeight = visibleCount * (props.buttonHeight + props.gap) - props.gap;
      const int trackY = dialogRect.bottom() - props.padding.bottom - trackHeight;
      const int barMargin = sheetRows ? SHEET_ROW_OUTSET : props.padding.right;
      const int16_t barX = fui::clampI16(dialogRect.right() - barMargin / 2 - barWidth / 2);
      const int thumbHeight = std::max<int>(barWidth, trackHeight * visibleCount / count);
      const int thumbY = trackY + (trackHeight - thumbHeight) * firstOption / (count - visibleCount);
      target.fill({barX, fui::clampI16(trackY), barWidth, fui::clampI16(trackHeight)},
                  fui::Paint::dither(fui::Color::LightGray));
      target.fill({barX, fui::clampI16(thumbY), barWidth, fui::clampI16(thumbHeight)},
                  fui::Paint::solid(fui::Color::Black));
    }
    // Atomically make this generation the one handleInput() reads, now that
    // every hit() call for this frame is done.
    interactions.publish();
    uiReady = true;
  }

  // Call after show() when the options answer a question: sheets then draw them
  // as buttons, and no option is marked as in use. The option the question is
  // about comes last.
  void styleAsPrompt() {
    currentOption = NO_CURRENT_OPTION;
    prompt = true;
  }
  // A static icon before the title of a prompt, on themes with sheets.
  void setTitleIcon(const freeink::Icon& icon) { titleIcon = &icon; }
  // Call after show() for a sheet of actions: an icon in front of each option,
  // and the subject line in the small font below the title. The array holds one
  // static icon per option. Themes without sheets ignore it.
  void setIcons(const freeink::Icon* const* optionIcons) {
    icons.assign(optionIcons, optionIcons + ownedStrings.size());
  }
  // Call after show(), on themes with sheets: each option is a setting with a
  // switch. Choosing one flips it and fires the callback, and the sheet stays
  // open until it is dismissed. Bit i of `on` is the state of option i.
  void styleAsSwitches(const uint32_t on) {
    switches = true;
    switchedOn = on;
  }
  // Call after show(), on themes with sheets: the current value of the setting
  // each option opens, at the end of its row.
  void setValues(std::vector<std::string> optionValues) { values = std::move(optionValues); }
  bool isActive() const { return active; }
  // An activity with an open sheet draws only the sheet, so it can't repaint
  // the page the control centre covered.
  bool blocksControlCenter() const { return active && UITheme::getInstance().getMetrics().optionSheet; }
  const char* optionLabel(int index) const { return ownedStrings[index].c_str(); }

  // Close without firing the callback (the surface under the popup is going
  // away, e.g. its host screen closes from outside the popup's own input).
  void dismiss() {
    active = false;
    onSelectCallback = nullptr;
  }

 private:
  // The render window and touch table only hold rows visible on screen.
  static constexpr int MAX_VISIBLE_OPTIONS = 16;
  static constexpr int MAX_PROMPT_OPTIONS = 3;
  static constexpr size_t INTERACTION_CAPACITY = MAX_VISIBLE_OPTIONS + 1;
  static constexpr freeink::ui::ActionId ACTION_OPTION = 1;
  static constexpr freeink::ui::ActionId ACTION_CHROME = 2;

  // A selected row's fill reaches this far past the text, which lines up with the title.
  static constexpr int16_t SHEET_ROW_OUTSET = 12;

  // A question or a message: title, text and one row of buttons. The last option
  // is the one the question is about.
  void renderPrompt(const GfxRenderer& renderer, freeink::ui::Frame<INTERACTION_CAPACITY>& frame,
                    const bool hasButtonHints) const {
    namespace fui = freeink::ui;
    using namespace message_page;
    constexpr int TEXT_GAP = 12;
    constexpr int ICON_GAP = 12;
    fui::DrawTarget& target = frame.target();
    const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
    const int left = safe.x + SHEET_SIDE_PADDING;
    const int width = safe.width - 2 * SHEET_SIDE_PADDING;

    struct Line {
      const std::string* text;
      fui::TextStyle style;
      int height = 0;
    };
    Line lines[] = {{&title, {}}, {&headline, {}}, {&message, {}}};
    lines[0].style.font = fui::GfxRendererTarget::FONT_BODY;
    lines[0].style.bold = true;
    lines[0].style.maxLines = 2;
    lines[1].style.font = FONT_LIST_LABEL;
    lines[1].style.maxLines = message.empty() ? 8 : 4;
    lines[2].style = lines[1].style;
    lines[2].style.maxLines = 6;
    const int iconWidth = titleIcon && !title.empty() ? titleIcon->w + ICON_GAP : 0;
    int height = SHEET_CONTENT_TOP;
    for (Line& line : lines) {
      if (line.text->empty()) continue;
      const int room = &line == lines ? width - iconWidth : width;
      line.height = fui::measureWrappedText(target, line.text->c_str(), line.style, fui::clampI16(room)).height;
      height += line.height + TEXT_GAP;
    }

    const int count = static_cast<int>(ownedStrings.size());
    const int halfWidth = (width - BUTTON_GAP) / 2;
    const auto fitsHalf = [&](const std::string& label) {
      constexpr int LABEL_PADDING = 24;
      return target.measureText(fui::GfxRendererTarget::FONT_BODY, label.c_str(), fui::TextStyle{}).width <=
             halfWidth - LABEL_PADDING;
    };
    const bool sideBySide = count == 2 && fitsHalf(ownedStrings[0]) && fitsHalf(ownedStrings[1]);
    const int rows = sideBySide ? 1 : count;
    height += SHEET_SIDE_PADDING - TEXT_GAP + rows * (BUTTON_HEIGHT + BUTTON_GAP) - BUTTON_GAP + SHEET_SIDE_PADDING;

    const fui::Rect sheet = fui::makeRect(safe.x, safe.y + safe.height - height, safe.width, height);
    drawSheetScrim(renderer, sheet.y, hasButtonHints);
    frame.hit(sheet, ACTION_CHROME, 0, fui::InputTouch);
    target.fill(sheet, fui::Paint::solid(fui::Color::White));
    drawSheetFrame(target, sheet);

    int y = sheet.y + SHEET_CONTENT_TOP;
    for (const Line& line : lines) {
      if (line.height == 0) continue;
      const int indent = &line == lines ? iconWidth : 0;
      if (indent > 0) {
        const int iconY = y + (target.lineHeight(line.style.font) - titleIcon->h) / 2;
        target.bitmap(fui::makeRect(left, iconY, titleIcon->w, titleIcon->h), fui::bitmapFromIcon(*titleIcon),
                      fui::BitmapMode::Center);
      }
      target.text(fui::makeRect(left + indent, y, width - indent, line.height), line.text->c_str(), line.style);
      y += line.height + TEXT_GAP;
    }

    const int top = sheet.bottom() - SHEET_SIDE_PADDING - rows * (BUTTON_HEIGHT + BUTTON_GAP) + BUTTON_GAP;
    const int selected = focus_highlight::visible() ? selectedIndex.load() : -1;
    for (int i = 0; i < count; ++i) {
      const int x = left + (sideBySide ? i * (halfWidth + BUTTON_GAP) : 0);
      const int buttonY = top + (sideBySide ? 0 : i * (BUTTON_HEIGHT + BUTTON_GAP));
      const fui::Rect rect = fui::makeRect(x, buttonY, sideBySide ? halfWidth : width, BUTTON_HEIGHT);
      frame.hit(rect, ACTION_OPTION, i, fui::InputTouch);
      drawButton(target, rect, ownedStrings[i].c_str(), i == count - 1, i == selected);
    }
  }

  static void applySheetStyle(freeink::ui::OptionDialogProps& props, const freeink::ui::ThemeTokens& theme,
                              const bool rows) {
    namespace fui = freeink::ui;
    props.padding = fui::Insets{SHEET_CONTENT_TOP, SHEET_SIDE_PADDING, SHEET_SIDE_PADDING, SHEET_SIDE_PADDING};
    // drawSheetFrame() rules the top edge only.
    props.styles.normal.borderWidth = 0;
    props.styles.normal.radius = 0;
    props.titleText.align = fui::TextAlign::Left;
    props.headlineText.align = fui::TextAlign::Left;
    props.headlineText.bold = props.title == nullptr;
    props.messageText.align = fui::TextAlign::Left;
    props.buttonStyles = theme.button;
    if (props.title || props.headline) props.contentHeight = 8;  // air above the options
    if (rows) {
      // drawSheetRows() draws the rows, with a rule in place of a gap.
      props.buttonText.font = FONT_LIST_LABEL;
      props.buttonStyles.normal.borderWidth = 0;
      props.buttonStyles.focused = props.buttonStyles.normal;
      // An even height keeps the rules' dots in the same columns: the dither
      // shifts by a pixel on every other line.
      props.buttonHeight = fui::clampI16((props.buttonHeight + props.gap + 1) / 2 * 2);
      props.gap = 0;
    } else {
      props.gap = 12;
      props.buttonStyles.focused = props.buttonStyles.selected;
    }
    props.buttonStyles.active = props.buttonStyles.normal;
  }

  // Other themes mark the option in use by its highlight only. Touch readers hide
  // that, so they get the check mark too.
  void drawCurrentMark(freeink::ui::DrawTarget& target, const freeink::ui::Rect rect,
                       const freeink::ui::OptionDialogProps& props, const int visibleCount, const int selected) const {
    namespace fui = freeink::ui;
    const int row = currentOption - firstOption;
    if (currentOption == NO_CURRENT_OPTION || row < 0 || row >= visibleCount) return;
    const freeink::Icon& check = icon_check_24;
    const int stride = props.buttonHeight + props.gap;
    const int y = rect.bottom() - props.padding.bottom - (visibleCount * stride - props.gap) + row * stride;
    const fui::Rect mark = fui::makeRect(rect.right() - props.padding.right - check.w - 8,
                                         y + (props.buttonHeight - check.h) / 2, check.w, check.h);
    fui::Paint ink = fui::Paint::solid(fui::Color::Black);
    if (currentOption == selected) {
      ink = props.buttonStyles.unset() ? ink : props.buttonStyles.focused.foreground;
    } else {
      // A long label can reach this far.
      target.fill(mark, fui::Paint::solid(fui::Color::White));
    }
    target.bitmap(mark, fui::bitmapFromIcon(check), fui::BitmapMode::Center, ink);
  }

  // The sheet's choices, spaced and separated like a list's rows.
  void drawSheetRows(freeink::ui::Frame<INTERACTION_CAPACITY>& frame, const freeink::ui::Rect rect,
                     const freeink::ui::OptionDialogProps& props, const freeink::ui::Paint separator,
                     const int visibleCount, const int selected) const {
    namespace fui = freeink::ui;
    fui::DrawTarget& target = frame.target();
    const freeink::Icon& check = icon_check_24;
    const int firstY = rect.bottom() - props.padding.bottom - visibleCount * props.buttonHeight;
    for (int row = 0; row < visibleCount; ++row) {
      const int index = firstOption + row;
      const bool isSelected = index == selected;
      const fui::Paint ink = fui::Paint::solid(isSelected ? fui::Color::White : fui::Color::Black);
      fui::Rect content = fui::makeRect(rect.x + props.padding.left, firstY + row * props.buttonHeight,
                                        rect.width - props.padding.left - props.padding.right, props.buttonHeight);
      const fui::Rect bounds =
          fui::makeRect(content.x - SHEET_ROW_OUTSET, content.y, content.width + SHEET_ROW_OUTSET * 2, content.height);
      frame.hit(bounds, ACTION_OPTION, index, fui::InputTouch);
      if (isSelected) {
        target.fill(bounds, fui::Paint::solid(fui::Color::Black), props.buttonStyles.normal.radius);
      } else if (row + 1 < visibleCount && index + 1 != selected) {
        target.fill(fui::makeRect(content.x, content.bottom() - 1, content.width, 1), separator);
      }
      if (index == currentOption) {
        target.bitmap(
            fui::makeRect(content.right() - check.w, content.y + (content.height - check.h) / 2, check.w, check.h),
            fui::bitmapFromIcon(check), fui::BitmapMode::Center, ink);
        content.width = fui::clampI16(content.width - check.w - 8);
      }
      if (switches) {
        constexpr int SWITCH_WIDTH = 48;
        const bool on = (switchedOn.load() >> index & 1U) != 0;
        const fui::Paint paper = fui::Paint::solid(isSelected ? fui::Color::Black : fui::Color::White);
        drawSheetSwitch(target, content.right(), content.y + content.height / 2, on, ink, paper);
        content.width = fui::clampI16(content.width - SWITCH_WIDTH - 8);
      }
      if (!icons.empty()) {
        constexpr int ICON_GAP = 16;
        const freeink::Icon& icon = *icons[index];
        target.bitmap(fui::makeRect(content.x, content.y + (content.height - icon.h) / 2, icon.w, icon.h),
                      fui::bitmapFromIcon(icon), fui::BitmapMode::Center, ink);
        content.x = fui::clampI16(content.x + icon.w + ICON_GAP);
        content.width = fui::clampI16(content.width - icon.w - ICON_GAP);
      }
      fui::TextStyle style = fui::textStyleWithForeground(props.buttonText, ink);
      if (!values.empty()) {
        // The name stays whole; a long value is cut.
        constexpr int VALUE_GAP = 16;
        const int name = std::min<int>(
            target.measureText(style.font, ownedStrings[index].c_str(), style).width + VALUE_GAP, content.width);
        fui::TextStyle valueStyle = style;
        valueStyle.font = FONT_LIST_DETAIL;
        valueStyle.align = fui::TextAlign::Right;
        target.text(fui::makeRect(content.x + name, content.y, content.width - name, content.height),
                    values[index].c_str(), valueStyle);
        content.width = fui::clampI16(name);
      }
      style.align = fui::TextAlign::Left;
      target.text(content, ownedStrings[index].c_str(), style);
    }
  }

  void confirmSelection() {
    if (switches) {
      const int index = selectedIndex.load();
      switchedOn.fetch_xor(1U << index);
      if (onSelectCallback) onSelectCallback(index);
      return;
    }
    active = false;
    // A selection can open another popup, for example to display an error.
    auto callback = std::move(onSelectCallback);
    if (callback) callback(selectedIndex.load());
  }

  void activate(int currentIndex, std::function<void(int)> onSelect) {
    const int count = static_cast<int>(ownedStrings.size());
    currentOption = currentIndex >= 0 && currentIndex < count ? currentIndex : NO_CURRENT_OPTION;
    selectedIndex = std::max(currentOption, 0);
    firstOption = 0;
    visibleOptions = 1;
    pendingScroll = 0;
    followSelection = true;
    onSelectCallback = std::move(onSelect);
    message.clear();
    prompt = false;
    titleIcon = nullptr;
    icons.clear();
    values.clear();
    switches = false;
    uiReady = false;
    active = count > 0;
  }

  bool active = false;
  std::string title;
  std::string headline;
  std::string message;
  std::vector<std::string> ownedStrings;
  std::vector<const freeink::Icon*> icons;
  std::vector<std::string> values;
  std::atomic<int> selectedIndex{0};
  int currentOption = NO_CURRENT_OPTION;
  bool prompt = false;
  bool switches = false;
  std::atomic<uint32_t> switchedOn{0};  // flipped by input, read by rendering
  const freeink::Icon* titleIcon = nullptr;
  // Only rendering moves the viewport; input queues scroll/follow requests.
  mutable int firstOption = 0;
  mutable std::atomic<int> visibleOptions{1};
  mutable std::atomic<int> pendingScroll{0};
  mutable std::atomic<bool> followSelection{true};
  std::function<void(int)> onSelectCallback;
  // Written by the render task (frame registration), routed by the loop task;
  // uiReady closes the rebuild window exactly like UiListActivity::uiReady.
  mutable freeink::ui::InteractionBuffer<INTERACTION_CAPACITY> interactions;
  mutable std::atomic<bool> uiReady{false};
};
