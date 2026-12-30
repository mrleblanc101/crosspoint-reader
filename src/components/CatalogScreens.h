#pragma once
#include <initializer_list>

#include "UiAppHost.h"

class GfxRenderer;

// Shared FreeInkUI screen builders for UiAppHost screens. The header is used by
// the network catalogs (the OPDS book browser and the SD-plugin catalogs), the
// library and the details screen; the centered message blocks and the
// download-progress screen are for the catalogs.

// An icon button at the right edge of the header; not drawn without an action.
struct CatalogHeaderButton {
  freeink::ui::BitmapRef icon{};
  freeink::ui::ActionId action = freeink::ui::NO_ACTION;
};

// Two views side by side in one outlined pill, left of the icon buttons; the one
// in use is filled. A tap on either half sends its value, 0 or 1.
struct CatalogHeaderSwitch {
  freeink::ui::BitmapRef icons[2]{};
  freeink::ui::ActionId action = freeink::ui::NO_ACTION;
  int current = 0;
};

// Draw the unified themed header (status band, title, rule, and a back button
// on touch boards) and reserve the button-hint band below the content.
// `adjacent` sits to the left of `trailing` and needs it. The back button acts
// as Button::Back unless backAction names an action the screen handles itself.
void catalogScreenHeader(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const char* title,
                         const CatalogHeaderButton& trailing = {}, const CatalogHeaderButton& adjacent = {},
                         freeink::ui::ActionId backAction = freeink::ui::NO_ACTION,
                         const CatalogHeaderSwitch* viewSwitch = nullptr);

// One line of a centered message block; bold marks a heading line.
struct CatalogLine {
  const char* text;
  bool bold = false;
};

// Vertically centered stack of short lines in the remaining content band
// (error screens, completion notices, sign-in hints).
void catalogCenteredBlock(UiAppHost::UiScreen& screen, std::initializer_list<CatalogLine> lines);

// Centered download screen: heading, item title, download progress and, when
// cancelAction is a real action, a Cancel button. A progress bar is shown when
// the total is known (total > 0), otherwise a running byte count.
void catalogDownloadScreen(UiAppHost::UiScreen& screen, const char* status, size_t progress, size_t total,
                           freeink::ui::ActionId cancelAction = freeink::ui::NO_ACTION);
