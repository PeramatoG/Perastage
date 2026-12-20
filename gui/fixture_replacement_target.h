/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "fixture_label_access.h"

namespace gui {
class FixtureReplacementTarget {
public:
  explicit FixtureReplacementTarget(const ConfigManager &cfg)
      : epoch(cfg.GetSceneEpoch()), revision(cfg.GetRenderRevision()),
        access(cfg.GetSceneAccessRevision()), selected(cfg.GetSelectionRevision()) {}

  bool Current(const ConfigManager &cfg, const std::vector<std::string> &ids) const {
    return epoch == cfg.GetSceneEpoch() && revision == cfg.GetRenderRevision() &&
        selected == cfg.GetSelectionRevision() && access == cfg.GetSceneAccessRevision() &&
        ids == cfg.GetSelectedFixtures() && CanEditFixtureSelection(cfg, ids);
  }

private:
  std::size_t epoch, revision, access, selected;
};
} // namespace gui
