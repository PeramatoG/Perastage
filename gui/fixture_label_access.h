#pragma once
#include "configmanager.h"

namespace gui {
inline bool CanEditFixtureSelection(const ConfigManager &cfg, const std::vector<std::string> &ids) {
  if (ids.empty()) return false;
  std::vector<perastage::scene_identity::ObjectReference> targets;
  targets.reserve(ids.size());
  for (const auto &uuid : ids) {
    if (!cfg.GetScene().fixtures.contains(uuid)) return false;
    targets.push_back({perastage::scene_identity::ObjectKind::Fixture, uuid});
  }
  return !cfg.GetSceneAccessIndex().Validate(targets, false, false);
}
inline bool CanEditFixtureLabels(const ConfigManager &cfg, const std::vector<std::string> &ids) {
  return CanEditFixtureSelection(cfg, ids);
}
} // namespace gui
