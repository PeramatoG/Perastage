// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvrscene.h"
#include "uuidutils.h"

#include <algorithm>
#include <string_view>

namespace perastage::organization {

// Allocates an identity across modeled, retained and definition ownership.
inline std::string AllocateSceneUuid(const MvrScene &scene,
                                     std::string_view reserved = {}) {
  for (int attempt = 0; attempt < 32; ++attempt) {
    auto uuid = GenerateUuid();
    if (uuid == reserved || !IsValidUuid(uuid) || scene.fixtures.contains(uuid) || scene.trusses.contains(uuid) ||
        scene.supports.contains(uuid) || scene.sceneObjects.contains(uuid) ||
        scene.groupObjects.contains(uuid) || scene.classes.contains(uuid) ||
        scene.positions.contains(uuid) || scene.layers.contains(uuid) ||
        scene.symdefs.contains(uuid))
      continue;
    const auto collides = [&](const auto &source) {
      return source && (source->nodeIndex.contains(uuid) ||
                        source->symbolOwnerIndex.contains(uuid));
    };
    const auto hasGeometrySymbol = [&](const auto &entry) {
      return std::ranges::any_of(entry.second.geometries, [&](const auto &geometry) {
        return geometry.sourceSymbolUuid == uuid;
      });
    };
    if (std::ranges::any_of(scene.trusses, [&](const auto &entry) {
          return entry.second.sourceSymbolUuid == uuid;
        }) || std::ranges::any_of(scene.supports, hasGeometrySymbol) ||
        std::ranges::any_of(scene.sceneObjects, hasGeometrySymbol))
      continue;
    if (!std::ranges::any_of(scene.sourceStructures, collides) &&
        !std::ranges::any_of(scene.symdefs, [&](const auto &entry) {
          return std::ranges::any_of(entry.second.symbols, [&](const auto &symbol) {
            return symbol.uuid == uuid;
          });
        }))
      return uuid;
  }
  return {};
}
} // namespace perastage::organization
