// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "configmanager.h"
#include "layer_identity.h"

namespace layerdomain {
// The default layer may be virtual until the first object is inserted.
inline std::string CreationLayer(ConfigManager &config) {
  const auto flags = config.GetSceneAccessFlags();
  const auto editable = [&](const std::string &id) {
    return !flags.locked.contains({perastage::scene_access::OrganizationKind::Layer, id});
  };
  const auto &layers = config.GetScene().layers;
  const auto &current = config.GetCurrentLayer();
  if ((current == DefaultLayerUuid() || layers.contains(current)) && editable(current))
    return current;
  std::string next;
  if (editable(DefaultLayerUuid()))
    next = DefaultLayerUuid();
  else
    for (const auto &[id, layer] : layers)
      if (editable(id) && (next.empty() || id < next)) next = id;
  if (!next.empty()) config.SetCurrentLayer(next);
  return next;
}
} // namespace layerdomain
