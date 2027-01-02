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
#include "autopatcher.h"
#include "patch/automatic_footprint.h"
#include <filesystem>
#include <map>

namespace AutoPatcher {
namespace {
namespace fs = std::filesystem;
// Resolves a fixture's footprint from its GDTF mode without guessing a missing footprint.
int ResolveFixtureChannelCount(const MvrScene &scene, const Fixture &fixture) {
  std::string fullPath;
  if (!fixture.gdtfSpec.empty()) {
    const auto native = [](const std::string &text) {
      return fs::path(std::u8string(text.begin(), text.end()));
    };
    const auto path = native(scene.basePath) / native(fixture.gdtfSpec);
    const auto bytes = path.u8string();
    fullPath.assign(bytes.begin(), bytes.end());
  }
  return dmx_patch::AutomaticWidth(fullPath, fixture.gdtfMode);
}

} // namespace

perastage::patch::FixturePatchResult AutoPatch(MvrScene &scene, int universe, int channel) {
  std::map<std::pair<std::string, std::string>, int> footprints;
  return AutoPatch(scene, universe, channel, [&](const MvrScene &target, const Fixture &fixture) {
    auto &size = footprints[{fixture.gdtfSpec, fixture.gdtfMode}];
    if (!size) size = ResolveFixtureChannelCount(target, fixture);
    return size;
  });
}

perastage::patch::FixturePatchResult AutoPatchSelection(
    MvrScene &scene, const std::vector<std::string> &selection) {
  std::map<std::pair<std::string, std::string>, int> footprints;
  return AutoPatchSelection(scene, selection, [&](const MvrScene &target, const Fixture &fixture) {
    auto &size = footprints[{fixture.gdtfSpec, fixture.gdtfMode}];
    if (!size) size = ResolveFixtureChannelCount(target, fixture);
    return size;
  });
}
} // namespace AutoPatcher
