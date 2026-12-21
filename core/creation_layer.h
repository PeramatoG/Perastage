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
  const auto &current = config.GetCurrentLayer();
  if (editable(current)) return current;
  // Never redirect a new object to an unrelated layer by UUID order.
  const auto fallback = DefaultLayerUuid();
  if (current != fallback) config.SetCurrentLayer(fallback);
  return editable(fallback) ? fallback : std::string{};
}
} // namespace layerdomain
