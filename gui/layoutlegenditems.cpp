/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "layoutlegenditems.h"
#include "filesystem_path_utils.h"

#include <filesystem>
#include <map>

#include <wx/filename.h>

#include "layouts/LegendPopulation.h"
#include "gdtf_metadata_summary.h"
#include <wx/intl.h>
#include "configmanager.h"
#include "fixtures/fixture_gdtf_resolution.h"
#include "symbols/project_fixture_symbol_runtime.h"
#include "gdtfloader.h"
#include "guiconfigservices.h"
#include "legendutils.h"

// Builds grouped layout legend entries with counts, channels, symbols, and
// colors.
std::vector<SharedLayoutLegendItem> BuildSharedLayoutLegendItems() {
  static const layouts::LayoutContentFilter all;
  return BuildLegendPopulation(GetDefaultGuiConfigServices().LegacyConfigManager().GetScene(), &all, false);
}

std::vector<SharedLayoutLegendItem> BuildLegendPopulation(
    const MvrScene &scene, const layouts::LayoutContentFilter *filter,
    bool includeManufacturer) {
  if (!filter) {
    SharedLayoutLegendItem missing;
    missing.typeName = _("Source viewport is missing").ToStdString(wxConvUTF8);
    missing.diagnostic = true;
    return {missing};
  }
  std::map<std::string, std::string> manufacturers, resolvedPaths;
  std::map<std::pair<std::string, std::string>, int> channels;
  const auto &basePath = scene.basePath;
  auto items = layouts::AggregateLegend(scene, *filter, [&](const Fixture &fixture) {
    std::string typeName = fixture.typeName;
    std::string fullPath;
    if (!fixture.gdtfSpec.empty()) {
      try {
        std::filesystem::path p =
            basePath.empty() ? PathUtils::PathFromUtf8(fixture.gdtfSpec)
                             : PathUtils::PathFromUtf8(basePath) /
                                   PathUtils::PathFromUtf8(fixture.gdtfSpec);
        fullPath = p.string();
      } catch (const std::exception &) {
        fullPath.clear();
      }
    }

    if (typeName.empty() && !fullPath.empty()) {
      wxFileName fn(fullPath);
      typeName = fn.GetFullName().ToStdString();
    }
    if (typeName.empty())
      typeName = "Unknown";

    auto [channel, fresh] = channels.try_emplace({fullPath, fixture.gdtfMode});
    if (fresh) channel->second = fullPath.empty() ? -1 : GetGdtfModeChannelCount(fullPath, fixture.gdtfMode);
    const int chCount = channel->second;
    auto [resolved, first] = resolvedPaths.try_emplace(fixture.gdtfSpec);
    if (first && !fixture.gdtfSpec.empty()) {
      gui::fixtures::FixtureGdtfResolution resolution;
      std::string error;
      if (gui::fixtures::ResolveFixtureGdtfDeterministic(
              fixture, scene, resolution, error, "build-layout-legend-items"))
        resolved->second = resolution.selectedPath;
    }
    auto symbolKey = symbols::BuildProjectFixtureSymbolSource(fixture);
    if (symbolKey.empty())
      symbolKey = ResolvedFixtureSymbolKey(fixture, resolved->second);
    const auto persistentSymbolIdentity = BuildFixturePersistentSymbolIdentity(fixture);
    std::string manufacturer;
    if (includeManufacturer) {
      auto [it, inserted] = manufacturers.try_emplace(resolved->second);
      if (inserted && !it->first.empty()) {
        GdtfMetadataSummary summary;
        if (LoadGdtfMetadataSummary(it->first, summary)) it->second = summary.manufacturer;
      }
      manufacturer = it->second;
    }
    return layouts::LegendFixtureData{typeName, symbolKey, persistentSymbolIdentity,
                                      resolved->second, manufacturer, chCount};
  });

  if (items.empty()) {
    SharedLayoutLegendItem item;
    item.typeName = _("No fixtures").ToStdString(wxConvUTF8);
    item.diagnostic = true;
    item.count = 0;
    items.push_back(item);
  }

  return items;
}
