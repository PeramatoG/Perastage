// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvrscene.h"
#include "uuidutils.h"

#include <algorithm>

namespace perastage::organization {

// Allocates an identity across modeled, retained and definition ownership.
inline std::string AllocateSceneUuid(const MvrScene &scene) {
  for (int attempt = 0; attempt < 32; ++attempt) {
    auto uuid = GenerateUuid();
    if (!IsValidUuid(uuid) || scene.fixtures.contains(uuid) || scene.trusses.contains(uuid) ||
        scene.supports.contains(uuid) || scene.sceneObjects.contains(uuid) ||
        scene.groupObjects.contains(uuid) || scene.classes.contains(uuid) ||
        scene.positions.contains(uuid) || scene.layers.contains(uuid) ||
        scene.symdefs.contains(uuid))
      continue;
    const auto collides = [&](const auto &source) {
      return source && (source->nodeIndex.contains(uuid) ||
                        source->symbolOwnerIndex.contains(uuid));
    };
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
