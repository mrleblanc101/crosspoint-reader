#pragma once
#include <FreeInkUIGfxRenderer.h>

#include <cstdint>

// Kept behind an enum so that only MessagePage.cpp holds the bitmaps.
enum class MessageIcon : uint8_t { None, Busy, Done, Error, Question };

// Full-screen message of themes with ThemeMetrics::messagePages: a large icon,
// a heading and a line or two of text, centred between header and buttons.
struct MessagePage {
  MessageIcon icon = MessageIcon::None;
  const char* heading = nullptr;
  const char* body = nullptr;
  // Label of the outlined button at the bottom of touch screens. Only for
  // screens where a tap anywhere continues: the button has no hit area of its own.
  const char* action = nullptr;
};

namespace message_page {
inline constexpr int16_t BUTTON_HEIGHT = 60;
inline constexpr int16_t BUTTON_GAP = 12;
inline constexpr int16_t SIDE_PADDING = 24;

void drawContent(freeink::ui::DrawTarget& target, freeink::ui::Rect band, const MessagePage& page);
// The primary button has a double outline; a selected one is solid ink.
void drawButton(freeink::ui::DrawTarget& target, freeink::ui::Rect rect, const char* label, bool primary,
                bool selected);
}  // namespace message_page

// Draws the page between the header and the button hints. Returns false, with
// nothing drawn, on themes that keep their own message layout.
bool drawMessagePage(const GfxRenderer& renderer, const MessagePage& page);
