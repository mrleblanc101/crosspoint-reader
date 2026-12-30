#pragma once

#include <cstdint>

// Row order of the plugin picker. The Apps screen wraps the plugins:
// Marketplace (the installed Hub or its installer), Online Catalogs, the other
// plugins, Manage. The plain picker lists the installer row and the plugins.
namespace pluginpicker {

struct Row {
  enum class Kind : uint8_t { None, InstallHub, Plugin, Catalogs, Manage };
  Kind kind = Kind::None;
  int plugin = -1;  // index of the installed plugin for Kind::Plugin
};

struct Layout {
  int pluginCount = 0;
  bool apps = false;
  bool installHubRow = false;
  bool hubIsFirstPlugin = false;  // a usable Hub, which discovery sorts first

  constexpr int rowCount() const { return pluginCount + (installHubRow ? 1 : 0) + (apps ? 2 : 0); }

  constexpr Row rowAt(int index) const {
    if (index < 0 || index >= rowCount()) return {};
    if (installHubRow && index-- == 0) return {Row::Kind::InstallHub};
    if (!apps) return {Row::Kind::Plugin, index};
    const int catalogsIndex = hubIsFirstPlugin ? 1 : 0;
    if (index < catalogsIndex) return {Row::Kind::Plugin, index};
    if (index-- == catalogsIndex) return {Row::Kind::Catalogs};
    if (index < pluginCount) return {Row::Kind::Plugin, index};
    return {Row::Kind::Manage};
  }
};

}  // namespace pluginpicker
