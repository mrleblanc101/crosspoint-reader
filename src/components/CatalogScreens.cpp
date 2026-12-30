#include "CatalogScreens.h"

#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <algorithm>
#include <numeric>

#include "HeaderBackTapTarget.h"
#include "UITheme.h"
#include "icons/headerIcons.h"

namespace fui = freeink::ui;

namespace {
constexpr int SWITCH_HALF_WIDTH = 42;
constexpr int SWITCH_HEIGHT = 36;

void drawHeaderSwitch(UiAppHost::UiScreen& screen, const int right, const int centerY,
                      const CatalogHeaderSwitch& props) {
  constexpr int RADIUS = SWITCH_HEIGHT / 2;
  constexpr int TOUCH_HEIGHT = 48;
  auto& target = screen.target();
  const auto ink = fui::Paint::solid(fui::Color::Black);
  const int left = right - 2 * SWITCH_HALF_WIDTH;
  for (int i = 0; i < 2; ++i) {
    const bool on = i == props.current;
    const fui::Rect half =
        fui::makeRect(left + i * SWITCH_HALF_WIDTH, centerY - SWITCH_HEIGHT / 2, SWITCH_HALF_WIDTH, SWITCH_HEIGHT);
    if (on) {
      target.fill(half, ink, RADIUS,
                  i == 0 ? fui::CornerTopLeft | fui::CornerBottomLeft : fui::CornerTopRight | fui::CornerBottomRight);
    }
    target.bitmap(half, props.icons[i], fui::BitmapMode::Center, on ? fui::Paint::solid(fui::Color::White) : ink);
    screen.frame().hit(fui::makeRect(half.x, centerY - TOUCH_HEIGHT / 2, half.width, TOUCH_HEIGHT), props.action,
                       static_cast<int16_t>(i), fui::InputTouch);
  }
  target.stroke(fui::makeRect(left, centerY - SWITCH_HEIGHT / 2, 2 * SWITCH_HALF_WIDTH, SWITCH_HEIGHT), ink, 2, RADIUS);
}
}  // namespace

void catalogScreenHeader(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const char* title,
                         const CatalogHeaderButton& trailing, const CatalogHeaderButton& adjacent,
                         const fui::ActionId backAction, const CatalogHeaderSwitch* viewSwitch) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& theme = screen.theme();
  fui::HeaderProps header;
  header.title = title;
  header.borderEdges = fui::EdgeBottom;
  // Same battery/clock band as every GUI.drawHeader screen; the header
  // heights are unified across themes, so the buttons derive from the band.
  GUI.applyHeaderStatus(renderer, header);
  const auto frameRect = screen.frame().screen();
  const fui::Rect band = BaseTheme::headerBand(renderer,
                                               fui::Rect{frameRect.x, static_cast<int16_t>(metrics.topPadding),
                                                         frameRect.width, static_cast<int16_t>(metrics.headerHeight)},
                                               header);
  if (gpio.hasTouch()) {
    header.leadingIcon = fui::bitmapFromIcon(icon_header_back_32);
    header.leadingAction = backAction;
    // Without its own action, the rect goes to HeaderBackTapTarget, which
    // MappedInputManager folds into Button::Back, so each page's own Back
    // handling applies (leaving a list, cancelling a download). The action id
    // only makes the header paint the button; no screen registers it.
    if (backAction == fui::NO_ACTION) {
      static constexpr fui::ActionId PAINT_ONLY_BACK = 0xFFFF;
      header.leadingAction = PAINT_ONLY_BACK;
      HeaderBackTapTarget::set(band.x + 4, band.y + 4 + header.actionOffsetY, header.leadingSize, header.leadingSize);
    }
    // Every state identical, like the trailing icons: no filled active box,
    // and a tap flash on the paint-only button (never cleared, since no
    // handler owns its action) renders the same as the resting state.
    header.leadingStyles = fui::plainStyles(fui::Paint::solid(fui::Color::Black));
  }
  // fui::header skips a button that has no icon or no action.
  header.trailingIcon = trailing.icon;
  header.trailingAction = trailing.action;
  header.trailingAdjacentIcon = adjacent.icon;
  header.trailingAdjacentAction = adjacent.action;
  header.titleText = theme.titleText;
  header.titleText.align = theme.headerTitleAlign;
  header.styles = theme.popup;
  if (header.styles.normal.border.kind == fui::PaintKind::None && theme.headerUnderline > 0) {
    header.styles.normal.border = fui::Paint::solid(fui::Color::Black);
    header.styles.normal.borderWidth = theme.headerUnderline;
  }
  header.trailingStyles = fui::plainStyles(fui::Paint::solid(fui::Color::Black));
  header.sidePadding = theme.headerSidePadding;
  header.minTouchSize = theme.minTouchSize;
  if (viewSwitch) header.rightReserve = 2 * SWITCH_HALF_WIDTH + 8;
  fui::header(screen.frame(), band, header);
  if (viewSwitch) {
    // Where fui::header() puts the leftmost of its trailing buttons.
    int right = band.right() - 12;
    if (trailing.icon) right -= header.trailingSize;
    if (adjacent.icon) right -= header.trailingSize + 4;
    drawHeaderSwitch(screen, right - 4, band.y + 4 + header.actionOffsetY + header.trailingSize / 2, *viewSwitch);
  }
  BaseTheme::drawStatusIcons(screen.target(), band, header);
  screen.setContentMarginFromScreen(UiAppHost::fullWidthContentMargin());
}

void catalogCenteredBlock(UiAppHost::UiScreen& screen, const std::initializer_list<CatalogLine> lines) {
  const int count = static_cast<int>(lines.size());
  if (count == 0) return;
  // Long lines (sign-in hints, server errors) wrap instead of clipping.
  fui::TextStyle centered = screen.theme().bodyText;
  centered.align = fui::TextAlign::Center;
  centered.maxLines = 4;
  const int16_t gap = screen.theme().spaceMd;
  const int16_t pad = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const int16_t width = static_cast<int16_t>(screen.body().width - 2 * pad);
  const auto styleOf = [&](const CatalogLine& line) {
    fui::TextStyle style = centered;
    style.bold = line.bold;
    return style;
  };
  const auto heightOf = [&](const CatalogLine& line) {
    const int16_t h = fui::measureWrappedText(screen.target(), line.text ? line.text : "", styleOf(line), width).height;
    return std::max(h, screen.target().lineHeight(centered.font));
  };
  const int blockH = std::accumulate(lines.begin(), lines.end(), gap * (count - 1),
                                     [&](const int sum, const CatalogLine& line) { return sum + heightOf(line); });
  const fui::Rect body = screen.body();
  if (body.height > blockH) screen.spacer(static_cast<int16_t>((body.height - blockH) / 2));
  int i = 0;
  for (const CatalogLine& line : lines) {
    const fui::Rect rect = screen.takeTop(heightOf(line), ++i < count ? gap : 0).inset(fui::Insets{0, pad, 0, pad});
    screen.target().text(rect, line.text ? line.text : "", styleOf(line));
  }
}

void catalogDownloadScreen(UiAppHost::UiScreen& screen, const char* status, const size_t progress, const size_t total,
                           const fui::ActionId cancelAction) {
  // Centered block: status line, item title, progress, optional cancel.
  const auto& theme = screen.theme();
  fui::TextStyle centered = theme.bodyText;
  centered.align = fui::TextAlign::Center;
  const int16_t lh = screen.target().lineHeight(centered.font);
  const int16_t gap = theme.spaceMd;
  const bool showBytes = total == 0;
  const int16_t progressH = showBytes ? lh : 16;
  const bool withCancel = cancelAction != fui::NO_ACTION;
  const int16_t btnH = withCancel ? theme.rowHeight : 0;
  // The item title gets two padded lines: long book titles wrap once and then
  // truncate, instead of running edge-to-edge in a single clipped line.
  fui::TextStyle title = centered;
  title.maxLines = 2;
  const int16_t titleH = static_cast<int16_t>(lh * 2);
  const int16_t pad = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const int16_t blockH = static_cast<int16_t>(lh + titleH + progressH + btnH + gap * (withCancel ? 3 : 2));
  const fui::Rect body = screen.body();
  if (body.height > blockH) screen.spacer(static_cast<int16_t>((body.height - blockH) / 2));

  screen.target().text(screen.takeTop(lh, gap), tr(STR_DOWNLOADING), centered);
  screen.target().text(screen.takeTop(titleH, gap).inset(fui::Insets{0, pad, 0, pad}), status, title);

  const fui::Rect progressArea = screen.takeTop(progressH, gap).inset(fui::Insets{0, 50, 0, 50});
  if (!showBytes) {
    fui::ProgressBarProps progressProps;
    progressProps.value = static_cast<int32_t>(progress);
    progressProps.max = static_cast<int32_t>(total);
    progressProps.border = fui::Paint::solid(fui::Color::Black);
    progressProps.borderWidth = 1;
    fui::progressBar(screen.frame(), progressArea, progressProps);
  } else {
    char bytes[24];
    if (progress >= 1024 * 1024) {
      snprintf(bytes, sizeof(bytes), "%u.%u MB", static_cast<unsigned>(progress >> 20),
               static_cast<unsigned>((progress >> 10) % 1024 * 10 / 1024));
    } else {
      snprintf(bytes, sizeof(bytes), "%u KB", static_cast<unsigned>(progress >> 10));
    }
    screen.target().text(progressArea, bytes, centered);
  }

  if (withCancel) {
    const fui::Rect btnArea = screen.takeTop(btnH);
    const int16_t btnW = static_cast<int16_t>(btnArea.width / 3);
    fui::ButtonProps cancel;
    cancel.label = tr(STR_CANCEL);
    cancel.action = cancelAction;
    // Themed button with an outline and the theme's control rounding, same
    // as the publication page's acquire button.
    cancel.styles = screen.theme().button;
    cancel.styles.normal.border = fui::Paint::solid(fui::Color::Black);
    cancel.styles.normal.borderWidth = 1;
    cancel.radius = screen.theme().controlRadius;
    screen.button(cancel,
                  fui::Rect{static_cast<int16_t>(btnArea.x + (btnArea.width - btnW) / 2), btnArea.y, btnW, btnH});
  }
}
