// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "scene_grouping.h"
#include <algorithm>
#include <tuple>
#include <unordered_set>

namespace selection {
struct ProjectedHit {
  scene_grouping::SceneTransformTarget identity;
  double x, y;
};

// Collect all eligible types before resolving a single screen-space sweep.
class ProjectedSelection {
public:
  void Add(std::vector<ProjectedHit> batch) {
    std::move(batch.begin(), batch.end(), std::back_inserter(hits));
  }

  // A perpendicular tie-break visits each band consistently. Both axes
  // reverse with the gesture. A stationary click uses reading order.
  template <class Selection>
  std::vector<scene_grouping::SceneTransformTarget> AppendTo(
      Selection &current, double dx, double dy) {
    if (dx == 0 && dy == 0) dx = 1;
    auto key = [&](const ProjectedHit &hit) {
      return std::tuple(hit.x * dx + hit.y * dy, hit.y * dx - hit.x * dy,
                        hit.identity.type, std::string_view(hit.identity.uuid));
    };
    std::sort(hits.begin(), hits.end(), [&](const auto &a, const auto &b) {
      return key(a) < key(b);
    });
    std::vector<scene_grouping::SceneTransformTarget> additions;
    std::unordered_set<std::string> fixtures(current.fixtures.begin(), current.fixtures.end());
    std::unordered_set<std::string> trusses(current.trusses.begin(), current.trusses.end());
    std::unordered_set<std::string> supports(current.supports.begin(), current.supports.end());
    std::unordered_set<std::string> objects(current.sceneObjects.begin(), current.sceneObjects.end());
    for (const auto &hit : hits) {
      const auto &id = hit.identity;
      auto append = [&](auto &seen, auto &members) {
        if (!id.uuid.empty() && seen.insert(id.uuid).second) {
          members.push_back(id.uuid);
          additions.push_back(id);
        }
      };
      switch (id.type) {
      case MvrNodeType::Fixture: append(fixtures, current.fixtures); break;
      case MvrNodeType::Truss: append(trusses, current.trusses); break;
      case MvrNodeType::Support: append(supports, current.supports); break;
      case MvrNodeType::SceneObject: append(objects, current.sceneObjects); break;
      default: break;
      }
    }
    return additions;
  }

private:
  std::vector<ProjectedHit> hits;
};
} // namespace selection
