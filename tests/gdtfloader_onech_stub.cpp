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
#include <string>
#include <vector>
#include "types.h"
#include "mesh.h"

struct GdtfObject { Mesh mesh; Matrix transform; };
struct GdtfChannelInfo {
    int channel = 0;
    std::string function;
    bool isVirtual = false;
};

bool LoadGdtf(const std::string&, std::vector<GdtfObject>&, std::string*) {
    return false;
}
int GetGdtfModeChannelCount(const std::string&, const std::string&) { return 1; }
namespace dmx_patch {
int AutomaticWidth(const std::string &path, const std::string &mode) {
  return GetGdtfModeChannelCount(path, mode);
}
}
std::vector<std::string> GetGdtfModes(const std::string&) { return {}; }
std::vector<GdtfChannelInfo> GetGdtfModeChannels(const std::string&, const std::string&) { return {}; }
std::string GetGdtfFixtureName(const std::string& gdtfPath) { return gdtfPath; }
// Returns an empty fixture manufacturer for importer tests.
std::string GetGdtfFixtureManufacturer(const std::string&) { return {}; }
// Returns no FixtureTypeID from the one-channel loader stub.
std::string GetGdtfFixtureTypeId(const std::string&) { return {}; }
std::string GetGdtfModelColor(const std::string&) { return "#000000"; }
bool GetGdtfProperties(const std::string&, float &w, float &p) {
    w = 0.0f;
    p = 0.0f;
    return false;
}
