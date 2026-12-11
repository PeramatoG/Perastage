// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "focus/focus_preferences.h"
#include "focus/evaluated_pose_cache.h"
#include "resource_reference_cache_key.h"
#include "resource_sync_system.h"
#include "viewer3d_types.h"

namespace viewer3d {
using SceneObjects = std::unordered_map<std::string, SceneObject>;

// Scene rendering and property inspection run on the GUI thread. Using one
// cache also keeps equivalent Pan/Tilt branches consistent across viewers.
inline perastage::focus::PoseCache &SceneFocusPoses() {
  static perastage::focus::PoseCache poses;
  return poses;
}

inline perastage::focus::Point RenderPoint(std::array<float, 3> point) {
  for (auto &component : point) component *= RENDER_SCALE;
  return point;
}

inline const SceneObject *FindFocusTarget(const SceneObjects &objects, const Fixture &fixture) {
  const auto point = objects.find(fixture.focus);
  return point != objects.end() && point->second.kind == SceneObjectKind::FocusPoint
      ? &point->second : nullptr;
}

inline std::string FindFocusResourceKey(const ResourceSyncState &state, const Fixture &fixture) {
  const auto resolved = state.resolvedGdtfSpecs.find(resources::BuildResourceReferenceCacheKey(fixture.gdtfSpec));
  return resolved == state.resolvedGdtfSpecs.end() || !resolved->second.attempted
      ? std::string{} : BuildGdtfResourceKey(resolved->second.resolvedPath, fixture.gdtfMode);
}

inline const perastage::focus::Pose *ResolveFixturePose(
    const ResourceSyncState &state, const Fixture &fixture, const SceneObject *target,
    const std::string &resourceKey, perastage::focus::Policy policy) {
  if (fixture.focus.empty()) return nullptr;
  const auto tree = state.loadedGdtfGeometryTrees.find(resourceKey);
  auto placement = fixture.transform;
  // MVR placement uses millimetres. GDTF geometry and render-space use metres.
  placement.o = RenderPoint(placement.o);
  return &SceneFocusPoses().Resolve(fixture.uuid, fixture.focus,
      tree != state.loadedGdtfGeometryTrees.end() ? tree->second.focusRig : nullptr,
      placement, target ? std::optional(RenderPoint(target->transform.o)) : std::nullopt, policy);
}

inline const Matrix &PosedPart(const GdtfObject &object, const perastage::focus::Pose *pose,
                              std::size_t part, std::size_t total) {
  return pose && pose->parts.size() == total ? pose->parts[part] : object.transform;
}

template <typename Config>
perastage::focus::Policy ReadFocusPolicy(const Config &config) {
  using namespace perastage::focus;
  return {ParseMode(config.GetValue(kMode).value_or("")), config.GetValue(kWholeModel) == "1"};
}
} // namespace viewer3d
