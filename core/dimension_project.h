// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "configmanager.h"
#include "dimensions/DimensionEdits.h"
#include "layer_identity.h"

namespace dimensions {

inline std::string EffectiveLayer(const MvrScene &scene, const LinearDimension &d) {
  return layerdomain::FindLayer(scene, d.layerUuid) ? d.layerUuid : layerdomain::DefaultLayerUuid();
}

inline bool LayerHidden(const MvrScene &scene, const LinearDimension &d,
                        const std::unordered_set<std::string> &hidden) {
  return hidden.contains(EffectiveLayer(scene, d));
}

inline bool Editable(const ConfigManager &config, const LinearDimension &d) {
  const auto layer = EffectiveLayer(config.GetScene(), d);
  const auto flags = config.GetSceneAccessFlags();
  return !flags.locked.contains({perastage::query::OrganizationKind::Layer, layer}) &&
         !LayerHidden(config.GetScene(), d, config.GetHiddenLayers());
}

template <typename Change>
bool EditProject(ConfigManager &config, std::span<const std::string> ids, Change change) {
  const auto expected = config.GetValue(kProjectKey);
  auto document = Read(expected);
  const auto previous = document.records;
  if (!EditRecords(document, ids, change, [&](const auto &d) { return Editable(config, d); }))
    return false;
  if (previous != document.records)
    return config.CommitDimensionMutation(expected, Write(document), "Edit dimensions");
  return true;
}

inline bool DeleteProject(ConfigManager &config, std::span<const std::string> ids) {
  const auto expected = config.GetValue(kProjectKey);
  auto document = Read(expected);
  for (const auto &id : ids) {
    const auto entry = std::ranges::find(document.records, id, &LinearDimension::id);
    if (entry == document.records.end() || !Editable(config, *entry)) return false;
  }
  std::erase_if(document.records, [&](const auto &record) {
    return std::ranges::find(ids, record.id) != ids.end();
  });
  return document.supported && config.CommitDimensionMutation(expected, Write(document), "Delete dimensions");
}

} // namespace dimensions
