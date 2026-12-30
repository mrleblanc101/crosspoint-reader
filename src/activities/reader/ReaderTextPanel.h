#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "NeoReaderUi.h"

class SdCardFontRegistry;

// The Appearance panel's state: Font, Layout and Advanced tabs over the text
// settings, and the list of choices of the row that is open. The page behind
// the panel is the preview, so every choice is applied at once.
class ReaderTextPanel {
 public:
  enum class Change : uint8_t {
    None,
    View,      // another tab or list: repaint the panel
    Settings,  // SETTINGS changed: save, lay the page out again
  };

  explicit ReaderTextPanel(const SdCardFontRegistry& registry) : registry(registry) {}

  void reset();
  // Fills the panel part of the model. The strings live as long as the panel.
  void describe(NeoReaderUi::SheetModel& model);
  int rowCount() const;
  // Row to open the panel's current view on.
  int initialRow() const;
  // Runs under the RenderLock: the render task reads SETTINGS and the lists.
  Change activate(int row);
  Change selectTab(int tab);
  Change stepTab(int direction);
  // Leaves an open list; None when the tabs are already showing.
  Change back();
  bool listOpen() const { return openItem != Item::None; }

 private:
  enum class Item : uint8_t {
    Family,
    Size,
    LineSpacing,
    Alignment,
    Margins,
    WordSpacing,
    CharacterSpacing,
    ParagraphIndent,
    ParagraphSpacing,
    FocusReading,
    Guidelines,
    Hyphenation,
    BookStyles,
    AntiAliasing,
    PublisherFonts,
    None,
  };
  struct Tab;
  static const Tab TABS[];

  // The on/off setting behind an item, or null when it opens a list.
  static uint8_t* toggleFor(Item item);
  static const char* nameOf(Item item);
  void openList(Item item);
  void choose(int option);
  std::string valueOf(Item item) const;

  const SdCardFontRegistry& registry;
  int tab = 0;
  Item openItem = Item::None;
  std::vector<std::string> options;
  int currentOption = 0;
};
