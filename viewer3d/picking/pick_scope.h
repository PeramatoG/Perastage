/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once

#include "viewer3d_types.h"
#include "viewport_interaction_scope.h"
#include <optional>

namespace viewer3d::picking {
using Target = Viewer3DItemType;

// Filter before writing depth. A rejected front ID cannot reveal the next hit.
struct PickScope {
  using Objects = viewport_interaction_scope::SceneObjectScope;
  std::optional<Target> category;
  Objects objects = Objects::All;

  static PickScope For(Target target, Objects scope, bool crossTable) {
    if (crossTable) return {};
    return {target, target == Target::SceneObject ? scope : Objects::All};
  }

  bool Includes(Target target) const { return !category || category == target; }
  bool UseSceneDepth(bool requested) const { return requested && !category; }
  bool operator==(const PickScope &) const = default;
};
} // namespace viewer3d::picking
