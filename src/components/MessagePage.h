#pragma once
#include <FreeInkUIGfxRenderer.h>

#include <cstdint>
#include <string>

// Kept behind an enum so that only MessagePage.cpp holds the bitmaps.
enum class MessageIcon : uint8_t {
  None,
  Busy,
  Done,
  Error,
  Wifi,
  WifiOff,
  Hotspot,
  Library,
  Usb,
  Image,
};

// Full-screen message of themes with ThemeMetrics::messagePages: a large icon,
// a heading and a line or two of text, centred between header and buttons.
struct MessagePage {
  MessageIcon icon = MessageIcon::None;
  const char* heading = nullptr;
  const char* body = nullptr;
  // Labels of the buttons at the bottom of touch screens, the first one solid ink, the second
  // one left of the first. They have no hit area of their own: the screen
  // continues on any tap, or asks messagePageButtonAt().
  const char* action = nullptr;
  const char* secondary = nullptr;
};

enum class MessageButton : uint8_t { None, Action, Secondary };

namespace message_page {
inline constexpr int16_t BUTTON_HEIGHT = 60;
inline constexpr int16_t BUTTON_GAP = 12;
inline constexpr int16_t SIDE_PADDING = 24;

void drawContent(freeink::ui::DrawTarget& target, freeink::ui::Rect band, const MessagePage& page);
// Labels shared with themes that print them as sentences or prefixes.
std::string withoutTrailingColon(const char* text);
bool buttonNeedsSmallText(const freeink::ui::DrawTarget& target, freeink::ui::Rect rect, const char* label);
// The primary button has a double outline; a selected one is solid ink. Text that
// does not fit gets the small size, which `smallText` also gives to a neighbour.
void drawButton(freeink::ui::DrawTarget& target, freeink::ui::Rect rect, const char* label, bool primary, bool selected,
                bool smallText = false);
}  // namespace message_page

// Draws the page between the header and the button hints. Returns false, with
// nothing drawn, on themes that keep their own message layout.
bool drawMessagePage(const GfxRenderer& renderer, const MessagePage& page);
// Which button of a page with both of them is at a point of a touch screen.
MessageButton messagePageButtonAt(const GfxRenderer& renderer, int x, int y);
// Whether the only button of a page is there.
bool messagePageActionAt(const GfxRenderer& renderer, int x, int y);

// Shown while the library index is made; blocks nothing itself. A page of its
// own, or the theme's popup over the current screen.
void showLibraryRebuilding(const GfxRenderer& renderer);
