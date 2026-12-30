#include "ReaderTextPanel.h"

#include <I18n.h>
#include <SdCardFontRegistry.h>
#include <VectorFontSupport.h>

#include <algorithm>
#include <cstring>
#include <iterator>

#include "CrossPointSettings.h"
#include "ReaderFontSizes.h"
#include "ReaderLineSpacing.h"
#include "SettingLabels.h"
#include "SettingsList.h"
#include "util/ParagraphIndentMigration.h"

using S = CrossPointSettings;

struct ReaderTextPanel::Tab {
  static constexpr int MAX_ITEMS = 6;
  StrId label;
  int count;
  Item items[MAX_ITEMS];
};

const ReaderTextPanel::Tab ReaderTextPanel::TABS[] = {
    {StrId::STR_FONT, 3, {Item::Family, Item::Size, Item::LineSpacing}},
    {StrId::STR_LAYOUT,
     6,
     {Item::Alignment, Item::Margins, Item::WordSpacing, Item::CharacterSpacing, Item::ParagraphIndent,
      Item::ParagraphSpacing}},
    {StrId::STR_ADVANCED,
     CROSSPOINT_VECTOR_FONTS ? 6 : 5,
     {Item::FocusReading, Item::Guidelines, Item::Hyphenation, Item::BookStyles, Item::AntiAliasing,
      Item::PublisherFonts}},
};

namespace {
constexpr int TAB_COUNT = 3;

std::string pointSize(const int points) { return std::to_string(points) + " pt"; }

// A stored value from a newer firmware can lie past the labels.
template <size_t N>
const char* labelAt(const StrId (&ids)[N], const uint8_t value) {
  return I18N.get(ids[std::min<size_t>(value, N - 1)]);
}

template <size_t N>
void addLabels(std::vector<std::string>& out, const StrId (&ids)[N]) {
  for (const StrId id : ids) out.emplace_back(I18N.get(id));
}

int stepIndex(const int value, const int min, const int max, const int step) {
  return (std::clamp(value, min, max) - min) / step;
}
}  // namespace

void ReaderTextPanel::reset() {
  tab = 0;
  openItem = Item::None;
  options.clear();
}

const char* ReaderTextPanel::nameOf(const Item item) {
  switch (item) {
    case Item::Family:
      return tr(STR_FONT);
    case Item::Size:
      return tr(STR_SIZE);
    case Item::LineSpacing:
      return tr(STR_LINE_SPACING);
    case Item::Alignment:
      return tr(STR_ALIGNMENT);
    case Item::Margins:
      return tr(STR_SCREEN_MARGIN);
    case Item::WordSpacing:
      return tr(STR_WORD_SPACING);
    case Item::CharacterSpacing:
      return tr(STR_CHARACTER_SPACING);
    case Item::ParagraphIndent:
      return tr(STR_PARAGRAPH_INDENTATION);
    case Item::ParagraphSpacing:
      return tr(STR_EXTRA_SPACING);
    case Item::FocusReading:
      return tr(STR_FOCUS_READING);
    case Item::Guidelines:
      return tr(STR_READING_GUIDELINES);
    case Item::Hyphenation:
      return tr(STR_HYPHENATION);
    case Item::BookStyles:
      return tr(STR_EMBEDDED_STYLE);
    case Item::AntiAliasing:
      return tr(STR_TEXT_AA);
    case Item::PublisherFonts:
      return tr(STR_PUBLISHER_FONTS);
    case Item::None:
      break;
  }
  return "";
}

uint8_t* ReaderTextPanel::toggleFor(const Item item) {
  switch (item) {
    case Item::ParagraphSpacing:
      return &SETTINGS.extraParagraphSpacing;
    case Item::FocusReading:
      return &SETTINGS.focusReadingEnabled;
    case Item::Guidelines:
      return &SETTINGS.readingGuidelinesEnabled;
    case Item::Hyphenation:
      return &SETTINGS.hyphenationEnabled;
    case Item::BookStyles:
      return &SETTINGS.embeddedStyle;
    case Item::AntiAliasing:
      return &SETTINGS.textAntiAliasing;
    default:
      return nullptr;
  }
}

std::string ReaderTextPanel::valueOf(const Item item) const {
  switch (item) {
    case Item::Family:
      return SETTINGS.sdFontFamilyName[0] != '\0' ? SETTINGS.sdFontFamilyName : tr(STR_NOTO_SANS);
    case Item::Size:
      // The size the reader draws: the stored one may not exist in this family.
      return pointSize(snapToNearestPointSize(readerFontPointSizes(&registry, SETTINGS.sdFontFamilyName),
                                              SETTINGS.fontPointSize));
    case Item::LineSpacing:
      return labelAt(LINE_SPACING_IDS, SETTINGS.lineSpacing);
    case Item::Alignment:
      return labelAt(ALIGNMENT_IDS, SETTINGS.paragraphAlignment);
    case Item::Margins:
      return std::to_string(SETTINGS.screenMargin);
    case Item::WordSpacing:
      return std::to_string(SETTINGS.wordSpacing) + "%";
    case Item::CharacterSpacing:
      return labelAt(CHARACTER_SPACING_IDS, SETTINGS.characterSpacing);
    case Item::ParagraphIndent:
      return SETTINGS.paragraphIndentSpaces == PARAGRAPH_INDENT_BOOK_STYLE
                 ? tr(STR_BOOK_S_STYLE)
                 : std::to_string(std::clamp<int>(SETTINGS.paragraphIndentSpaces, 0, 5));
    case Item::PublisherFonts:
      return labelAt(PUBLISHER_FONTS_IDS, SETTINGS.publisherFonts);
    default:
      return "";
  }
}

void ReaderTextPanel::openList(const Item item) {
  options.clear();
  currentOption = 0;
  switch (item) {
    case Item::Family: {
      const auto& families = registry.getFamilies();
      options.reserve(S::BUILTIN_FONT_COUNT + families.size());
      options.emplace_back(tr(STR_NOTO_SANS));
      // A chosen SD font that is missing now: no check, so every row can be chosen.
      if (SETTINGS.sdFontFamilyName[0] != '\0') currentOption = -1;
      for (const auto& family : families) {
        if (family.name == SETTINGS.sdFontFamilyName) currentOption = static_cast<int>(options.size());
        options.push_back(family.name);
      }
      break;
    }
    case Item::Size: {
      const auto sizes = readerFontPointSizes(&registry, SETTINGS.sdFontFamilyName);
      const uint8_t current = snapToNearestPointSize(sizes, SETTINGS.fontPointSize);
      options.reserve(sizes.size());
      for (const uint8_t size : sizes) {
        if (size == current) currentOption = static_cast<int>(options.size());
        options.push_back(pointSize(size));
      }
      break;
    }
    case Item::LineSpacing:
      addLabels(options, LINE_SPACING_IDS);
      currentOption = SETTINGS.lineSpacing;
      break;
    case Item::Alignment:
      addLabels(options, ALIGNMENT_IDS);
      currentOption = SETTINGS.paragraphAlignment;
      break;
    case Item::Margins:
      for (int m = S::SCREEN_MARGIN_MIN; m <= S::SCREEN_MARGIN_MAX; m += S::SCREEN_MARGIN_STEP) {
        options.push_back(std::to_string(m));
      }
      currentOption =
          stepIndex(SETTINGS.screenMargin, S::SCREEN_MARGIN_MIN, S::SCREEN_MARGIN_MAX, S::SCREEN_MARGIN_STEP);
      break;
    case Item::WordSpacing:
      addLabels(options, WORD_SPACING_IDS);
      currentOption = stepIndex(SETTINGS.wordSpacing, S::WORD_SPACING_MIN, S::WORD_SPACING_MAX, S::WORD_SPACING_STEP);
      break;
    case Item::CharacterSpacing:
      addLabels(options, CHARACTER_SPACING_IDS);
      currentOption = SETTINGS.characterSpacing;
      break;
    case Item::ParagraphIndent:
      options = paragraphIndentOptionLabels();
      currentOption = paragraphIndentToMenuIndex(SETTINGS.paragraphIndentSpaces);
      break;
    case Item::PublisherFonts:
      addLabels(options, PUBLISHER_FONTS_IDS);
      currentOption = SETTINGS.publisherFonts;
      break;
    default:
      return;
  }
  if (options.empty()) return;
  currentOption = std::clamp(currentOption, -1, static_cast<int>(options.size()) - 1);
  openItem = item;
}

void ReaderTextPanel::choose(const int option) {
  const auto value = static_cast<uint8_t>(option);
  switch (openItem) {
    case Item::Family:
      if (option < S::BUILTIN_FONT_COUNT) {
        SETTINGS.fontFamily = value;
        SETTINGS.sdFontFamilyName[0] = '\0';
      } else {
        strncpy(SETTINGS.sdFontFamilyName, options[option].c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
        SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
      }
      break;
    case Item::Size: {
      const auto sizes = readerFontPointSizes(&registry, SETTINGS.sdFontFamilyName);
      if (option < static_cast<int>(sizes.size())) SETTINGS.fontPointSize = sizes[option];
      break;
    }
    case Item::LineSpacing:
      SETTINGS.lineSpacing = value;
      break;
    case Item::Alignment:
      SETTINGS.paragraphAlignment = value;
      break;
    case Item::Margins:
      SETTINGS.screenMargin = static_cast<uint8_t>(S::SCREEN_MARGIN_MIN + option * S::SCREEN_MARGIN_STEP);
      break;
    case Item::WordSpacing:
      SETTINGS.wordSpacing = static_cast<uint8_t>(S::WORD_SPACING_MIN + option * S::WORD_SPACING_STEP);
      break;
    case Item::CharacterSpacing:
      SETTINGS.characterSpacing = value;
      break;
    case Item::ParagraphIndent:
      SETTINGS.paragraphIndentSpaces = paragraphIndentFromMenuIndex(value);
      break;
    case Item::PublisherFonts:
      SETTINGS.publisherFonts = value;
      break;
    default:
      break;
  }
}

int ReaderTextPanel::rowCount() const { return listOpen() ? static_cast<int>(options.size()) : TABS[tab].count; }

int ReaderTextPanel::initialRow() const { return listOpen() ? std::max(0, currentOption) : 0; }

ReaderTextPanel::Change ReaderTextPanel::activate(const int row) {
  if (row < 0 || row >= rowCount()) return Change::None;
  if (listOpen()) {
    // The list stays open, so the next choice can be compared on the page.
    if (row == currentOption) return Change::None;
    choose(row);
    currentOption = row;
    return Change::Settings;
  }
  const Item item = TABS[tab].items[row];
  if (uint8_t* setting = toggleFor(item)) {
    *setting = *setting ? 0 : 1;
    return Change::Settings;
  }
  openList(item);
  return listOpen() ? Change::View : Change::None;
}

ReaderTextPanel::Change ReaderTextPanel::selectTab(const int index) {
  if (index < 0 || index >= TAB_COUNT || (index == tab && !listOpen())) return Change::None;
  tab = index;
  openItem = Item::None;
  return Change::View;
}

ReaderTextPanel::Change ReaderTextPanel::stepTab(const int direction) {
  return listOpen() ? Change::None : selectTab((tab + direction + TAB_COUNT) % TAB_COUNT);
}

ReaderTextPanel::Change ReaderTextPanel::back() {
  if (!listOpen()) return Change::None;
  openItem = Item::None;
  options.clear();
  return Change::View;
}

void ReaderTextPanel::describe(NeoReaderUi::SheetModel& model) {
  static_assert(TAB_COUNT <= NeoReaderUi::MAX_TABS);
  model.panel = true;
  // The page behind is the preview: leave a third of it in view.
  model.maxHeightPercent = 66;
  model.rowCount = rowCount();
  if (listOpen()) {
    model.title = nameOf(openItem);
    model.row = [this](const int i, NeoReaderUi::Row& row) {
      row.label = options[i].c_str();
      row.current = i == currentOption;
    };
    return;
  }
  model.tabCount = TAB_COUNT;
  model.activeTab = tab;
  for (int i = 0; i < TAB_COUNT; ++i) model.tabs[i] = I18N.get(TABS[i].label);
  model.row = [this](const int i, NeoReaderUi::Row& row) {
    const Item item = TABS[tab].items[i];
    row.label = nameOf(item);
    if (const uint8_t* setting = toggleFor(item)) {
      row.toggle = true;
      row.checked = *setting != 0;
    } else {
      row.value = valueOf(item);
      row.opens = true;
    }
  };
}
