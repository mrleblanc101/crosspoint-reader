#pragma once

#include <HalGPIO.h>
#include <I18n.h>

#include <cstddef>
#include <cstdint>

#include "CrossPointSettings.h"

// Top-level groups on the Settings screen, in display order. End doubles as
// "no section" where one is optional. Only Neo has Sleep as a group of its own;
// in the other themes its rows are part of Display.
enum class SettingsSection : uint8_t { General, Display, Sleep, Reader, Controls, Library, Network, End };

inline constexpr size_t SETTINGS_SECTION_COUNT = static_cast<size_t>(SettingsSection::End);

// Neo groups the settings by Design v1. Keys on disk and the web page's groups
// are the same in every theme.
inline bool neoSettingsGroups() { return SETTINGS.uiTheme == CrossPointSettings::NEO; }

// Neo's Files and Online Catalogs screens have their options behind a header
// button when the touch controller answers. Otherwise the Files options are rows
// of the Library group, and the catalog options are rows below the servers.
inline bool optionsInHeader() { return neoSettingsGroups() && gpio.hasTouch(); }

inline StrId settingsSectionTitle(const SettingsSection section) {
  switch (section) {
    case SettingsSection::General:
      return neoSettingsGroups() ? StrId::STR_GROUP_GENERAL : StrId::STR_SETTINGS_GENERAL;
    case SettingsSection::Display:
      return neoSettingsGroups() ? StrId::STR_GROUP_APPEARANCE : StrId::STR_CAT_DISPLAY;
    case SettingsSection::Sleep:
      return StrId::STR_SLEEP;
    case SettingsSection::Reader:
      return StrId::STR_CAT_READER;
    case SettingsSection::Controls:
      return StrId::STR_CAT_CONTROLS;
    case SettingsSection::Library:
      return StrId::STR_LIBRARY;
    case SettingsSection::Network:
      return StrId::STR_SETTINGS_NETWORK;
    case SettingsSection::End:
      break;
  }
  return StrId::STR_NONE_OPT;
}
