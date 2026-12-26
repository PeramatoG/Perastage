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
#include "gdtfloader.h"
#include <filesystem>

namespace AutoPatcher {
namespace {
namespace fs = std::filesystem;
// Resolves a fixture's footprint from its GDTF mode with a safe fallback.
int ResolveFixtureChannelCount(const MvrScene &scene, const Fixture &fixture) {
  std::string fullPath;
  if (!fixture.gdtfSpec.empty()) {
    const fs::path path = scene.basePath.empty()
                              ? fs::path(fixture.gdtfSpec)
                              : fs::path(scene.basePath) / fixture.gdtfSpec;
    fullPath = path.string();
  }
  const int channelCount = GetGdtfModeChannelCount(fullPath, fixture.gdtfMode);
  return channelCount > 0 ? channelCount : 1;
}

} // namespace

perastage::patch::FixturePatchResult AutoPatch(MvrScene &scene, int universe, int channel) {
  return AutoPatch(scene, universe, channel, ResolveFixtureChannelCount);
}

perastage::patch::FixturePatchResult AutoPatchSelection(
    MvrScene &scene, const std::vector<std::string> &selection) {
  return AutoPatchSelection(scene, selection, ResolveFixtureChannelCount);
}
} // namespace AutoPatcher
