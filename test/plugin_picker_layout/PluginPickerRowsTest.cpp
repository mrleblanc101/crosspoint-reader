#include <gtest/gtest.h>

#include "PluginPickerRows.h"

using pluginpicker::Layout;
using pluginpicker::Row;
using Kind = Row::Kind;

namespace {
void expectRow(const Layout& layout, const int index, const Kind kind, const int plugin = -1) {
  const Row row = layout.rowAt(index);
  EXPECT_EQ(row.kind, kind) << "row " << index;
  EXPECT_EQ(row.plugin, plugin) << "row " << index;
}
}  // namespace

TEST(PluginPickerRows, PlainPickerListsInstallerThenPlugins) {
  const Layout layout{.pluginCount = 2, .installHubRow = true};
  ASSERT_EQ(layout.rowCount(), 3);
  expectRow(layout, 0, Kind::InstallHub);
  expectRow(layout, 1, Kind::Plugin, 0);
  expectRow(layout, 2, Kind::Plugin, 1);
  expectRow(layout, 3, Kind::None);
  expectRow(layout, -1, Kind::None);
}

TEST(PluginPickerRows, AppsPutsInstalledHubFirst) {
  const Layout layout{.pluginCount = 3, .apps = true, .hubIsFirstPlugin = true};
  ASSERT_EQ(layout.rowCount(), 5);
  expectRow(layout, 0, Kind::Plugin, 0);
  expectRow(layout, 1, Kind::Catalogs);
  expectRow(layout, 2, Kind::Plugin, 1);
  expectRow(layout, 3, Kind::Plugin, 2);
  expectRow(layout, 4, Kind::Manage);
}

TEST(PluginPickerRows, AppsOffersInstallerWithoutHub) {
  const Layout layout{.pluginCount = 1, .apps = true, .installHubRow = true};
  ASSERT_EQ(layout.rowCount(), 4);
  expectRow(layout, 0, Kind::InstallHub);
  expectRow(layout, 1, Kind::Catalogs);
  expectRow(layout, 2, Kind::Plugin, 0);
  expectRow(layout, 3, Kind::Manage);
}

TEST(PluginPickerRows, AppsOffersInstallerWithoutPlugins) {
  const Layout layout{.apps = true, .installHubRow = true};
  ASSERT_EQ(layout.rowCount(), 3);
  expectRow(layout, 0, Kind::InstallHub);
  expectRow(layout, 1, Kind::Catalogs);
  expectRow(layout, 2, Kind::Manage);
}

TEST(PluginPickerRows, AppsWithOnlyTheHub) {
  const Layout layout{.pluginCount = 1, .apps = true, .hubIsFirstPlugin = true};
  ASSERT_EQ(layout.rowCount(), 3);
  expectRow(layout, 0, Kind::Plugin, 0);
  expectRow(layout, 1, Kind::Catalogs);
  expectRow(layout, 2, Kind::Manage);
}

TEST(PluginPickerRows, AppsWithoutPluginsKeepsFixedRows) {
  const Layout layout{.apps = true};
  ASSERT_EQ(layout.rowCount(), 2);
  expectRow(layout, 0, Kind::Catalogs);
  expectRow(layout, 1, Kind::Manage);
  expectRow(layout, 2, Kind::None);
}
