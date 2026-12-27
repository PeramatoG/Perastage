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
#include <cassert>
#include <unordered_set>
#include <cstdio>
#include <wx/init.h>

#include "riderimporter.h"
#include "configmanager.h"
#include "fixture.h"
#include "autopatcher.h"
#include "properties/screen_geometry.h"
#include "filesystem_path_utils.h"
#include <filesystem>

int main(int argc, char **argv) {
    wxInitializer initializer;
    assert(initializer.IsOk());
    assert(argc >= 2);

    auto &cfg = ConfigManager::Get();
    cfg.Reset();
    RiderImporter importer;
    assert(importer.Import(argv[1]));

    const auto &scene = cfg.GetScene();
    std::unordered_set<int> channels;
    for (const auto &p : scene.fixtures) {
        const Fixture &f = p.second;
        assert(!f.address.empty());
        int universe = 0, channel = 0;
        std::sscanf(f.address.c_str(), "%d.%d", &universe, &channel);
        assert(universe == 1);
        channels.insert(channel);
    }
    assert(channels.size() == scene.fixtures.size());
    const auto data = PathUtils::PathFromUtf8(argv[1]).parent_path();
    const auto read = [&](const char *name) {
        return RiderImporter::LoadText(PathUtils::PathToUtf8(data / name));
    };
    cfg.Reset();
    auto unsupported = RiderImporter::AnalyzeText(read("rider_unsupported_natural_language_es.txt"));
    assert(unsupported.filteredText.find("en adelante:") == std::string::npos);
    assert(RiderImporter::ImportText(unsupported.filteredText, {}, true));
    assert(cfg.GetScene().fixtures.size() == 55);
    assert(!RiderImporter::ImportText("LX1\n2147483647 Wash\n"));
    assert(cfg.GetScene().fixtures.size() == 55);
    cfg.Reset();
    cfg.SetValue("rider_autopatch", "0");
    assert(RiderImporter::ImportText("LX1\n3 Wash\n", {}, true));
    assert(cfg.GetScene().fixtures.size() == 3);
    for (const auto &[id, f] : cfg.GetScene().fixtures)
        assert(f.address.empty());
    cfg.Reset();
    cfg.SetValue("rider_autopatch", "1");
    assert(RiderImporter::ImportText("FLOOR\n1560 Wash\n", {}, true));
    assert(cfg.GetScene().fixtures.size() == 1560);
    for (const auto &[id, f] : cfg.GetScene().fixtures)
        assert(!f.address.empty());
    cfg.Reset();
    auto structured = read("rider_aurora_tour_2026.txt");
    auto parsed = RiderImporter::AnalyzeText(structured);
    assert(parsed.fixtureTypes.size() == 13);
    // The documented three-coordinate form anchors the start. Use Y,Z
    // for a centred run while keeping the original input as a regression.
    for (auto offset = structured.find("(0, "); offset != std::string::npos;
         offset = structured.find("(0, "))
        structured.erase(offset + 1, 3);
    parsed = RiderImporter::AnalyzeText(structured);
    bool patch = false;
    assert(RiderImporter::ImportText(parsed.filteredText, [&](const auto &step) {
        if (step.stage == "Running Auto Patch...") patch = true;
    }, true));
    auto &tour = cfg.GetScene();
    assert(patch && tour.fixtures.size() == 134 && tour.supports.size() == 32);
    assert(tour.trusses.size() == 35 && tour.sceneObjects.size() == 1);
    std::unordered_set<int> ids;
    for (const auto &[id, f] : tour.fixtures) {
        assert(!f.address.empty() && ids.insert(f.fixtureId).second);
        if (!f.positionName.empty() && f.positionName != "UNASSIGNED")
            assert(tour.positions.at(f.position) == f.positionName);
    }
    for (const auto &[id, h] : tour.supports)
        assert(tour.positions.at(h.position) == h.positionName);
    float left = 0, right = 0;
    for (const auto &[id, t] : tour.trusses) {
        assert(tour.positions.at(t.position) == t.positionName);
        if (t.positionName != "LX1") continue;
        left = std::min(left, t.transform.o[0]);
        right = std::max(right, t.transform.o[0] + static_cast<float>(t.lengthMm));
    }
    assert(left == -8000 && right == 8000);
    const auto sizes = perastage::screen::Measure(tour.sceneObjects.begin()->second);
    assert(sizes && (*sizes)[0] == 8 && (*sizes)[1] == 4.5 && std::abs((*sizes)[2] - .1) < .001);
    const auto address = tour.fixtures.begin()->second.address;
    assert(!AutoPatcher::AutoPatch(tour, 1, 1, [](const auto &, const auto &) { return 513; }));
    assert(tour.fixtures.begin()->second.address == address);
    return 0;
}
